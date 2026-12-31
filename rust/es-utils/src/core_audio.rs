//! The rules of the sound of ES: background music, mixer voices, volumes, sound effects and screen reader.
//!
//! The files, SDL, espeak, PulseAudio and ALSA stay in C++. Here are the decisions and the state that do not
//! need them.

use crate::case;
use crate::disk::Cache;
use crate::music::{self, Music};
use crate::numbers;
use crate::os::OsStrExt;
use crate::path;
use crate::song;
use crate::sound;
use crate::text_to_speech;
use std::borrow::Cow;
use std::ffi::OsStr;
use std::path::Path;

/// The loudest volume of the mixer.
pub const MAX_VOLUME: f32 = 128.0;
/// The most sound effects that play at the same time.
pub const MAX_VOICES: usize = 16;
/// The volume of PulseAudio that is 100 %.
pub const PULSE_VOLUME_NORM: u32 = 0x10000;

/// What to play when a music ends on its own.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum MusicEnd {
    None,
    ReplayTheme,
    PlayRandom,
}

/// What a change of playlist asks to play.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PlaylistAction {
    None,
    SameSong,
    PlayTheme,
    PlayRandom,
}

/// What stopping the music does.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum StopMusic {
    None,
    Stop,
    FadeOut(i32),
}

/// The song to play, or why no song is chosen.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum FavoriteAction {
    /// No favorite song: they are turned off.
    Disabled,
    /// A song was already playing and had to continue.
    AlreadyPlaying,
    /// The place of the favorite to play.
    Play(usize),
}

/// What the mixer must do before trying to play a new music.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct PlayMusicPlan {
    pub stop: bool,
    pub play: bool,
}

/// The system, the theme and the settings that choose the music of a playlist.
pub struct PlaylistRequest<'a> {
    pub force: bool,
    pub theme_music: bool,
    pub per_system: bool,
    pub directory_path: Option<&'a [u8]>,
    pub bgsound_path: Option<&'a [u8]>,
}

/// What AudioManager keeps between two calls.
pub struct AudioState {
    current_music: bool,
    initialized: bool,
    current_song: Vec<u8>,
    song_name_changed: bool,
    system_name: Vec<u8>,
    current_theme_music_directory: Vec<u8>,
    current_music_path: Vec<u8>,
    playing_system_theme_song: Vec<u8>,
    video_playing: bool,
    music_volume: f32,
}

impl Default for AudioState {
    fn default() -> Self {
        Self::new()
    }
}

impl AudioState {
    pub fn new() -> Self {
        Self {
            current_music: false,
            initialized: false,
            current_song: Vec::new(),
            song_name_changed: false,
            system_name: Vec::new(),
            current_theme_music_directory: Vec::new(),
            current_music_path: Vec::new(),
            playing_system_theme_song: b"none".to_vec(),
            video_playing: false,
            music_volume: MAX_VOLUME,
        }
    }

    /// What `init` does before opening the audio device.
    pub fn reset_for_init(&mut self) {
        self.song_name_changed = false;
        self.playing_system_theme_song = b"none".to_vec();
    }

    pub fn set_initialized(&mut self, initialized: bool) {
        self.initialized = initialized;
    }

    pub fn is_initialized(&self) -> bool {
        self.initialized
    }

    pub fn music_volume(&self) -> f32 {
        self.music_volume
    }

    pub fn set_music_volume(&mut self, volume: f32) {
        self.music_volume = volume;
    }

    /// The volume after the time of a frame: down while a video plays, then up. False when it stays the same.
    pub fn update_volume(&mut self, loudest: i32, milliseconds: i32) -> bool {
        let next = music::next_volume(self.music_volume, loudest, self.video_playing, milliseconds);
        if let Some(next) = next {
            self.music_volume = next;
        }
        next.is_some()
    }

    /// Whether a video is playing now, and so whether the music goes down.
    pub fn set_video_playing(
        &mut self,
        state: bool,
        background_music: bool,
        video_lowers_music: bool,
        video_audio: bool,
    ) {
        if !self.initialized || !background_music {
            return;
        }
        self.video_playing = state && video_lowers_music && video_audio;
    }

    pub fn is_song_playing(&self) -> bool {
        self.current_music
    }

    pub fn song_name_changed(&self) -> bool {
        self.song_name_changed
    }

    pub fn reset_song_name_changed(&mut self) {
        self.song_name_changed = false;
    }

    pub fn current_song(&self) -> &[u8] {
        &self.current_song
    }

    pub fn current_music_path(&self) -> &[u8] {
        &self.current_music_path
    }

    pub fn playing_theme_song(&self) -> &[u8] {
        &self.playing_system_theme_song
    }

    /// The title of a song that starts, from its tags or else from its file name.
    pub fn play_song(&mut self, song_path: &[u8]) {
        if song_path == self.current_song.as_slice() {
            return;
        }
        if song_path.is_empty() {
            self.song_name_changed = true;
            self.current_song.clear();
            return;
        }
        let title = song::title(Path::new(OsStr::from_bytes(song_path)));
        self.set_song_name(&title);
    }

    fn set_song_name(&mut self, title: &[u8]) {
        if title == self.current_song.as_slice() {
            return;
        }
        self.current_song = title.to_vec();
        self.song_name_changed = true;
    }

    /// A song started playing: its title is read, it is remembered and a theme song stops repeating.
    pub fn song_started(&mut self, song_path: &[u8], count: usize, music: &mut Music) {
        self.play_song(song_path);
        let count = if count == 0 { music.count() } else { count };
        music.remember(song_path, count);
        self.playing_system_theme_song.clear();
    }

    /// Whether a random song may replace the current one.
    pub fn random_allowed(&self, continue_if_playing: bool) -> bool {
        !(self.current_music && continue_if_playing)
    }

    /// Whether another random song may be tried after one could not be played.
    pub fn random_retry(&self) -> bool {
        self.initialized && !self.current_music
    }

    /// The favorite to play, or why none is played.
    pub fn favorite_action(
        &self,
        count: usize,
        continue_if_playing: bool,
        mut random: impl FnMut(usize) -> usize,
    ) -> FavoriteAction {
        if count == 0 {
            return FavoriteAction::Disabled;
        }
        if self.current_music && continue_if_playing {
            return FavoriteAction::AlreadyPlaying;
        }
        FavoriteAction::Play(random(count) % count)
    }

    /// Whether the music stops, fades out, or stays as it is.
    pub fn stop_music(&mut self, fade_out: bool) -> StopMusic {
        if !self.current_music {
            return StopMusic::None;
        }
        self.current_music_path.clear();
        self.current_music = false;
        if fade_out {
            StopMusic::FadeOut(500)
        } else {
            StopMusic::Stop
        }
    }

    /// The mixer work before a new music replaces the previous one. A song is only marked as playing when the mixer
    /// accepted it.
    pub fn play_music_plan(&mut self, background_music: bool) -> PlayMusicPlan {
        if !self.initialized {
            return PlayMusicPlan::default();
        }
        let stop = if self.current_music {
            self.current_music = false;
            self.current_music_path.clear();
            true
        } else {
            false
        };
        PlayMusicPlan {
            stop,
            play: background_music,
        }
    }

    pub fn music_started(&mut self, path: &[u8]) {
        self.current_music = true;
        self.current_music_path = path.to_vec();
    }

    /// The music reached its end on its own.
    pub fn music_finished(&mut self, background_music: bool) -> MusicEnd {
        self.current_music = false;
        self.current_music_path.clear();
        if !background_music {
            return MusicEnd::None;
        }
        if !self.playing_system_theme_song.is_empty() {
            MusicEnd::ReplayTheme
        } else {
            MusicEnd::PlayRandom
        }
    }

    /// The beginning of a change of playlist: true when the system changed, or when it is forced.
    pub fn change_playlist_start(&mut self, system_folder: &[u8], force: bool) -> bool {
        if !force && self.system_name.as_slice() == system_folder {
            return false;
        }
        self.system_name = system_folder.to_vec();
        self.current_theme_music_directory.clear();
        true
    }

    /// Chooses the music of the system: its theme sound, or the random playlist.
    pub fn choose_playlist(
        &mut self,
        request: &PlaylistRequest,
        exists: impl FnOnce(&[u8]) -> bool,
        canonical: impl FnOnce(&[u8]) -> Vec<u8>,
    ) -> PlaylistAction {
        if request.theme_music {
            if let Some(directory) = request.directory_path {
                if !request.per_system {
                    self.current_theme_music_directory = directory.to_vec();
                }
            }

            let mut background = Vec::new();
            if let Some(path) = request.bgsound_path {
                if exists(path) {
                    let canonical = canonical(path);
                    if canonical == self.current_music_path {
                        return PlaylistAction::SameSong;
                    }
                    background = canonical;
                }
            }
            if !background.is_empty() {
                self.playing_system_theme_song = background;
                return PlaylistAction::PlayTheme;
            }
        }

        if request.force || !self.playing_system_theme_song.is_empty() || request.per_system {
            PlaylistAction::PlayRandom
        } else {
            PlaylistAction::None
        }
    }

    /// Looks for the songs of the theme, else those of the user, else those of ES.
    pub fn find_songs(
        &mut self,
        music: &mut Music,
        user_music_path: &[u8],
        es_music_path: &[u8],
        per_system: bool,
        cache: Option<&Cache>,
    ) -> bool {
        let system = per_system.then_some(self.system_name.as_slice());
        for folder in [
            self.current_theme_music_directory.as_slice(),
            user_music_path,
            es_music_path,
        ] {
            if !folder.is_empty() && music.find(folder, system, cache) {
                return true;
            }
        }
        false
    }
}

/// The music folder of the favorites: the one of the user, or else the one of ES.
pub fn favorite_music_folder<'a>(user_music_path: &'a [u8], es_music_path: &'a [u8]) -> &'a [u8] {
    if user_music_path.is_empty() {
        es_music_path
    } else {
        user_music_path
    }
}

/// A voice that was started: its id and whether the oldest voice was dropped to make room.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct VoiceAdded {
    pub id: i32,
    pub dropped_oldest: bool,
}

#[derive(Clone, Copy, Debug)]
struct VoiceSlot {
    id: i32,
    position: usize,
}

/// The voices of the mixer: their ids and where they are in their samples.
pub struct Voices {
    slots: Vec<VoiceSlot>,
    next_id: i32,
}

impl Default for Voices {
    fn default() -> Self {
        Self::new()
    }
}

impl Voices {
    pub fn new() -> Self {
        Self {
            slots: Vec::new(),
            next_id: 1,
        }
    }

    /// Stops every voice, without forgetting the next id.
    pub fn clear(&mut self) {
        self.slots.clear();
    }

    /// Starts a voice, dropping the oldest one when all the voices are busy.
    pub fn add(&mut self) -> VoiceAdded {
        let dropped_oldest = if self.slots.len() >= MAX_VOICES {
            self.slots.remove(0);
            true
        } else {
            false
        };
        let id = self.next_id;
        self.next_id = self.next_id.wrapping_add(1);
        if self.next_id <= 0 {
            self.next_id = 1;
        }
        self.slots.push(VoiceSlot { id, position: 0 });
        VoiceAdded { id, dropped_oldest }
    }

    pub fn is_playing(&self, id: i32) -> bool {
        self.slots.iter().any(|slot| slot.id == id)
    }

    /// Stops the voices with this id. The bits tell which places of the list were removed.
    pub fn stop(&mut self, id: i32) -> u32 {
        let mut removed = 0u32;
        let mut index = 0usize;
        self.slots.retain(|slot| {
            let keep = slot.id != id;
            if !keep && index < 32 {
                removed |= 1u32 << index;
            }
            index += 1;
            keep
        });
        removed
    }

    /// Adds every voice to `out`, one after the other, and forgets those that reached their end. The bits tell which
    /// places are still playing.
    pub fn mix(&mut self, out: &mut [f32], sounds: &[&[f32]]) -> u32 {
        let mut kept = 0u32;
        let mut index = 0usize;
        self.slots.retain_mut(|slot| {
            let sound = sounds.get(index).copied().unwrap_or_default();
            slot.position = sound::add_sound(out, sound, slot.position);
            let alive = slot.position < sound.len();
            if alive && index < 32 {
                kept |= 1u32 << index;
            }
            index += 1;
            alive
        });
        kept
    }
}

/// What the mixer does once a music reached its end or faded out.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct MusicMixEnd {
    pub destroy: bool,
    pub finished: bool,
}

pub fn music_mix_end(
    faded_out: bool,
    decoder_done: bool,
    got_frames: i32,
    frames: i32,
    available: i32,
) -> MusicMixEnd {
    let ended = decoder_done && got_frames < frames && available <= 0;
    MusicMixEnd {
        destroy: faded_out || ended,
        finished: ended && !faded_out,
    }
}

/// The audio formats that `AudioDecoder` can read, in the order it tries them.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum DecoderKind {
    Wav = 0,
    Vorbis = 1,
    Flac = 2,
    Mp3 = 3,
}

/// The decoder to try for a file, then every one of them in turn.
pub fn decoder_order(path: &[u8]) -> Vec<DecoderKind> {
    let extension = case::lower(path::extension(path, true));
    let preferred = match extension.as_slice() {
        b".mp3" => Some(DecoderKind::Mp3),
        b".ogg" | b".oga" => Some(DecoderKind::Vorbis),
        b".flac" => Some(DecoderKind::Flac),
        b".wav" => Some(DecoderKind::Wav),
        _ => None,
    };
    preferred
        .into_iter()
        .chain([Wav, Vorbis, Flac, Mp3])
        .collect()
}

use DecoderKind::{Flac, Mp3, Vorbis, Wav};

/// A volume in the 0..100 range.
pub fn clamp_volume(volume: i32) -> i32 {
    volume.clamp(0, 100)
}

/// The volume of an ALSA mixer element, in percents.
pub fn alsa_percent(raw: i64, min: i64, max: i64) -> i32 {
    let raw = raw - min;
    let volume = if raw > 0 {
        let value = (raw as f64 * 100.0) / ((max - min) as f64) + 0.5;
        value as i32
    } else {
        0
    };
    clamp_volume(volume)
}

/// The raw value of an ALSA mixer element for a volume in percents.
pub fn alsa_raw(volume: i32, min: i64, max: i64) -> i64 {
    let volume = i64::from(clamp_volume(volume));
    (volume * (max - min) / 100) + min
}

/// The volume of PulseAudio, in percents.
pub fn pulse_percent(raw: u32) -> i32 {
    let norm = u64::from(PULSE_VOLUME_NORM);
    ((u64::from(raw) * 100 + norm / 2) / norm) as i32
}

/// The raw volume of PulseAudio for a volume in percents.
pub fn pulse_volume(volume: i32) -> u32 {
    (f64::from(volume) * f64::from(PULSE_VOLUME_NORM) / 100.0) as u32
}

/// The volume that PulseAudio starts with, from the value of the system configuration.
pub fn initial_pulse_volume(value: &[u8]) -> i32 {
    if value.is_empty() {
        100
    } else {
        numbers::to_integer(value)
    }
}

/// Whether an element of an ALSA mixer is a playback volume that can be used.
pub fn mixer_control_usable(has_playback_volume: bool, is_active: bool) -> bool {
    has_playback_volume && is_active
}

/// The name of a mixer or a sound card: the one of the settings when it is not empty.
pub fn setting_override<'a>(current: &'a [u8], setting: &'a [u8]) -> Cow<'a, [u8]> {
    if setting.is_empty() {
        Cow::Borrowed(current)
    } else {
        Cow::Borrowed(setting)
    }
}

/// What a sound effect keeps: its file and the voice that plays it.
pub struct SoundState {
    path: Vec<u8>,
    channel: i32,
}

impl Default for SoundState {
    fn default() -> Self {
        Self::new()
    }
}

impl SoundState {
    pub fn new() -> Self {
        Self {
            path: Vec::new(),
            channel: -1,
        }
    }

    pub fn set_path(&mut self, path: &[u8]) {
        self.path = path.to_vec();
    }

    pub fn path(&self) -> &[u8] {
        &self.path
    }

    /// Whether the file of the sound has to be loaded.
    pub fn should_load(
        &self,
        audio_initialized: bool,
        exists: impl FnOnce(&[u8]) -> bool,
        enable_sounds: bool,
    ) -> bool {
        if !audio_initialized || self.path.is_empty() {
            return false;
        }
        exists(&self.path) && enable_sounds
    }

    pub fn can_play(&self, has_sample: bool, enable_sounds: bool) -> bool {
        has_sample && enable_sounds
    }

    pub fn channel(&self) -> i32 {
        self.channel
    }

    pub fn set_channel(&mut self, channel: i32) {
        self.channel = channel;
    }

    pub fn is_playing(&self, voice_playing: impl FnOnce(i32) -> bool) -> bool {
        self.channel >= 0 && voice_playing(self.channel)
    }

    /// The channel to stop, or nothing when the sound is not playing.
    pub fn take_channel(&mut self) -> Option<i32> {
        if self.channel < 0 {
            return None;
        }
        Some(std::mem::replace(&mut self.channel, -1))
    }
}

/// The language of the environment for the screen reader: `LANGUAGE`, else `LANG`, when it has at least four letters.
pub fn env_language<'a>(language: Option<&'a [u8]>, lang: Option<&'a [u8]>) -> Option<&'a [u8]> {
    language
        .filter(|value| value.len() >= 4)
        .or_else(|| lang.filter(|value| value.len() >= 4))
}

/// What the screen reader keeps: whether espeak is there, whether it is initialized and whether it speaks.
pub struct TtsState {
    is_available: bool,
    initialized: bool,
    enabled: bool,
}

impl Default for TtsState {
    fn default() -> Self {
        Self::new()
    }
}

impl TtsState {
    pub fn new() -> Self {
        Self {
            is_available: false,
            initialized: false,
            enabled: false,
        }
    }

    pub fn is_available(&self) -> bool {
        self.is_available
    }

    pub fn is_initialized(&self) -> bool {
        self.initialized
    }

    pub fn is_enabled(&self) -> bool {
        self.enabled
    }

    /// Initializes espeak, and gives it the language of the environment. Does nothing when it is already initialized.
    /// The environment is only read once espeak answered.
    pub fn init(
        &mut self,
        initialize: &mut impl FnMut() -> bool,
        environment: impl FnOnce() -> (Option<Vec<u8>>, Option<Vec<u8>>),
        set_voice: &mut impl FnMut(&[u8], &[u8]),
    ) {
        if self.initialized {
            return;
        }
        self.is_available = initialize();
        if !self.is_available {
            return;
        }
        self.initialized = true;
        let (language_env, lang_env) = environment();
        if let Some(language) = env_language(language_env.as_deref(), lang_env.as_deref()) {
            let voice = text_to_speech::voice(language);
            set_voice(language, voice.as_bytes());
        }
    }

    /// Stops espeak. The availability that was known stays.
    pub fn deinit(&mut self, terminate: &mut impl FnMut()) {
        if !self.initialized {
            return;
        }
        self.enabled = false;
        terminate();
        self.initialized = false;
    }

    /// Turns the screen reader on or off, saying it when it is available.
    #[allow(clippy::too_many_arguments)]
    pub fn enable(
        &mut self,
        value: bool,
        play_say: bool,
        initialize: &mut impl FnMut() -> bool,
        environment: impl FnOnce() -> (Option<Vec<u8>>, Option<Vec<u8>>),
        set_voice: &mut impl FnMut(&[u8], &[u8]),
        terminate: &mut impl FnMut(),
        say_message: &mut impl FnMut(bool),
    ) {
        if value == self.enabled {
            if !value && self.initialized {
                self.deinit(terminate);
            }
            return;
        }

        if value && !self.initialized {
            self.init(initialize, environment, set_voice);
            if !self.initialized {
                return;
            }
        }

        if self.is_available && play_say {
            self.enabled = true;
            say_message(value);
        }

        self.enabled = value;

        if !value {
            self.deinit(terminate);
        }
    }

    /// Tells the text, when the screen reader is on.
    #[allow(clippy::too_many_arguments)]
    pub fn say(
        &mut self,
        text: &[u8],
        expand: bool,
        language: Option<&[u8]>,
        set_voice: &mut impl FnMut(&[u8], &[u8]),
        is_playing: &mut impl FnMut() -> bool,
        cancel: &mut impl FnMut(),
        synth: &mut impl FnMut(&[u8]),
    ) {
        if !self.is_available || !self.enabled || text.is_empty() {
            return;
        }

        if let Some(language) = language.filter(|language| !language.is_empty()) {
            let voice = text_to_speech::voice(language);
            set_voice(language, voice.as_bytes());
        }

        if !expand && is_playing() {
            cancel();
        }

        synth(text);
    }

    /// The state that a toggle asks for.
    pub fn toggle_target(&self) -> bool {
        !self.enabled
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};

    fn audio() -> AudioState {
        let mut state = AudioState::new();
        state.set_initialized(true);
        state
    }

    #[test]
    fn music_state_begins_as_in_cpp() {
        let mut state = AudioState::new();
        assert!(!state.is_initialized());
        assert!(!state.is_song_playing());
        assert!(!state.song_name_changed());
        assert_eq!(state.music_volume(), 128.0);
        assert_eq!(state.playing_theme_song(), b"none");
        state.play_song(b"/music/a.ogg");
        assert!(state.song_name_changed());
        state.reset_song_name_changed();
        state.set_music_volume(42.0);
        state.reset_for_init();
        assert!(!state.song_name_changed());
        assert_eq!(state.playing_theme_song(), b"none");
        assert_eq!(state.music_volume(), 42.0);
        assert_eq!(state.current_song(), b"a");
    }

    #[test]
    fn song_titles_and_flags() {
        let mut state = AudioState::new();
        state.play_song(b"");
        assert!(!state.song_name_changed());
        state.play_song(b"/music/Some song.ogg");
        assert!(state.song_name_changed());
        assert_eq!(state.current_song(), b"Some song");
        state.reset_song_name_changed();
        state.play_song(b"/music/Some song.ogg");
        assert!(!state.song_name_changed());
        state.play_song(b"/music/Other.mp3");
        assert!(state.song_name_changed());
        state.reset_song_name_changed();
        state.play_song(b"");
        assert!(state.song_name_changed());
        assert_eq!(state.current_song(), b"");
        state.reset_song_name_changed();
        state.play_song(b"");
        assert!(!state.song_name_changed());
        state.set_song_name(b"same");
        state.reset_song_name_changed();
        state.set_song_name(b"same");
        assert!(!state.song_name_changed());
    }

    #[test]
    fn song_started_clears_theme_song_and_remembers() {
        let mut state = AudioState::new();
        state.playing_system_theme_song = b"theme.ogg".to_vec();
        let mut music = Music::default();
        state.song_started(b"/music/a.ogg", 0, &mut music);
        assert_eq!(state.playing_theme_song(), b"");
        assert_eq!(state.current_song(), b"a");
    }

    #[test]
    fn volume_follows_video() {
        let mut state = audio();
        state.set_music_volume(128.0);
        assert!(!state.update_volume(128, 16));

        state.set_video_playing(true, true, true, true);
        assert!(state.update_volume(128, 16));
        assert_eq!(state.music_volume(), 126.0);
        assert!(state.update_volume(128, 16));
        assert_eq!(state.music_volume(), 124.0);

        state.set_video_playing(false, true, true, true);
        assert!(state.update_volume(128, 8));
        assert_eq!(state.music_volume(), 125.0);
        assert!(state.update_volume(128, 8));
        assert_eq!(state.music_volume(), 126.0);
        assert!(state.update_volume(128, 32));
        assert_eq!(state.music_volume(), 128.0);
        assert!(!state.update_volume(128, 8));

        // a video cannot lower the volume below one twentieth of the loudest, at least one
        state.set_video_playing(true, true, true, true);
        state.set_music_volume(1.0);
        assert!(!state.update_volume(7, 800));
        assert_eq!(state.music_volume(), 1.0);
    }

    #[test]
    fn video_playing_guards() {
        let mut state = AudioState::new();
        state.set_video_playing(true, true, true, true);
        assert!(!state.video_playing);
        state.set_initialized(true);
        state.set_video_playing(true, false, true, true);
        assert!(!state.video_playing);
        state.set_video_playing(true, true, false, true);
        assert!(!state.video_playing);
        state.set_video_playing(true, true, true, false);
        assert!(!state.video_playing);
        state.set_video_playing(true, true, true, true);
        assert!(state.video_playing);
        state.set_video_playing(true, false, false, false);
        assert!(state.video_playing);
        state.set_video_playing(false, true, false, false);
        assert!(!state.video_playing);
    }

    #[test]
    fn playing_and_stopping_music() {
        let mut state = AudioState::new();
        assert_eq!(state.play_music_plan(true), PlayMusicPlan::default());
        assert!(!state.is_song_playing());

        state.set_initialized(true);
        assert_eq!(
            state.play_music_plan(true),
            PlayMusicPlan {
                stop: false,
                play: true
            }
        );
        state.music_started(b"/a.ogg");
        assert!(state.is_song_playing());
        assert_eq!(state.current_music_path(), b"/a.ogg");

        // background music is turned off: the current song stops first
        assert_eq!(
            state.play_music_plan(false),
            PlayMusicPlan {
                stop: true,
                play: false
            }
        );
        assert!(!state.is_song_playing());
        assert_eq!(state.current_music_path(), b"");

        assert_eq!(state.stop_music(true), StopMusic::None);
        state.music_started(b"/b.ogg");
        assert_eq!(state.stop_music(false), StopMusic::Stop);
        assert!(!state.is_song_playing());
        assert_eq!(state.current_music_path(), b"");
        state.music_started(b"/c.ogg");
        assert_eq!(state.stop_music(true), StopMusic::FadeOut(500));
        assert!(!state.is_song_playing());
    }

    #[test]
    fn music_end_chooses_theme_or_random() {
        let mut state = audio();
        state.music_started(b"/a.ogg");
        state.playing_system_theme_song.clear();
        assert_eq!(state.music_finished(false), MusicEnd::None);
        assert!(!state.is_song_playing());
        assert_eq!(state.current_music_path(), b"");

        state.music_started(b"/b.ogg");
        assert_eq!(state.music_finished(true), MusicEnd::PlayRandom);

        state.music_started(b"/c.ogg");
        state.playing_system_theme_song = b"/theme.ogg".to_vec();
        assert_eq!(state.music_finished(true), MusicEnd::ReplayTheme);
    }

    #[test]
    fn playlist_start_and_choice() {
        let mut state = audio();
        assert!(state.change_playlist_start(b"nes", false));
        // the same system is ignored, even after a forced start
        assert!(!state.change_playlist_start(b"nes", false));
        assert!(state.change_playlist_start(b"nes", true));
        assert!(!state.change_playlist_start(b"nes", false));
        assert!(state.change_playlist_start(b"snes", false));

        // theme music off: directory is not used, and no background sound is played
        state.playing_system_theme_song.clear();
        let request = PlaylistRequest {
            force: false,
            theme_music: false,
            per_system: false,
            directory_path: Some(b"/theme/music"),
            bgsound_path: Some(b"/song.ogg"),
        };
        assert_eq!(
            state.choose_playlist(
                &request,
                |_| panic!("not checked"),
                |_| panic!("not checked")
            ),
            PlaylistAction::None
        );
        assert_eq!(state.current_theme_music_directory, b"");
        assert_eq!(state.playing_theme_song(), b"");

        // a directory is kept only when not per system
        assert!(state.change_playlist_start(b"genesis", true));
        let request = PlaylistRequest {
            force: true,
            theme_music: true,
            per_system: false,
            directory_path: Some(b"/theme/music"),
            bgsound_path: None,
        };
        assert_eq!(
            state.choose_playlist(
                &request,
                |_| panic!("not checked"),
                |_| panic!("not checked")
            ),
            PlaylistAction::PlayRandom
        );
        assert_eq!(state.current_theme_music_directory, b"/theme/music");

        assert!(state.change_playlist_start(b"genesis", true));
        let request = PlaylistRequest {
            force: false,
            theme_music: true,
            per_system: true,
            directory_path: Some(b"/theme/music"),
            bgsound_path: None,
        };
        assert_eq!(
            state.choose_playlist(
                &request,
                |_| panic!("not checked"),
                |_| panic!("not checked")
            ),
            PlaylistAction::PlayRandom
        );
        assert_eq!(state.current_theme_music_directory, b"");

        // missing background sound: only exists is called
        state.playing_system_theme_song.clear();
        let request = PlaylistRequest {
            force: false,
            theme_music: true,
            per_system: false,
            directory_path: None,
            bgsound_path: Some(b"/missing.ogg"),
        };
        assert_eq!(
            state.choose_playlist(
                &request,
                |path| {
                    assert_eq!(path, b"/missing.ogg");
                    false
                },
                |_| panic!("not checked")
            ),
            PlaylistAction::None
        );
        assert_eq!(state.playing_theme_song(), b"");

        // an existing background sound is canonicalized and remembered
        state.playing_system_theme_song.clear();
        let request = PlaylistRequest {
            force: false,
            theme_music: true,
            per_system: false,
            directory_path: None,
            bgsound_path: Some(b"bg.ogg"),
        };
        assert_eq!(
            state.choose_playlist(
                &request,
                |path| path == b"bg.ogg",
                |path| [b"/theme/", path].concat()
            ),
            PlaylistAction::PlayTheme
        );
        assert_eq!(state.playing_theme_song(), b"/theme/bg.ogg");

        // the same song is already playing
        state.current_music_path = b"/theme/bg.ogg".to_vec();
        state.playing_system_theme_song.clear();
        assert_eq!(
            state.choose_playlist(&request, |_| true, |_| b"/theme/bg.ogg".to_vec()),
            PlaylistAction::SameSong
        );
        assert_eq!(state.playing_theme_song(), b"");

        // without theme music, a remembered theme song or per system asks for a random song
        state.playing_system_theme_song = b"/old.ogg".to_vec();
        let request = PlaylistRequest {
            force: false,
            theme_music: false,
            per_system: false,
            directory_path: None,
            bgsound_path: None,
        };
        assert_eq!(
            state.choose_playlist(&request, |_| panic!(), |_| panic!()),
            PlaylistAction::PlayRandom
        );
    }

    #[test]
    fn random_music_guards() {
        let mut state = AudioState::new();
        assert!(state.random_allowed(true));
        assert!(!state.random_retry());
        state.set_initialized(true);
        assert!(state.random_retry());
        state.music_started(b"/a.ogg");
        assert!(!state.random_allowed(true));
        assert!(state.random_allowed(false));
        assert!(!state.random_retry());
    }

    #[test]
    fn favorite_choices() {
        let mut state = audio();
        let mut calls = 0;
        let action = |state: &AudioState, count, continue_playing, calls: &mut i32| {
            state.favorite_action(count, continue_playing, |max| {
                *calls += 1;
                assert_eq!(max, 3);
                1
            })
        };
        assert_eq!(
            action(&state, 0, true, &mut calls),
            FavoriteAction::Disabled
        );
        assert_eq!(calls, 0);
        assert_eq!(
            action(&state, 3, false, &mut calls),
            FavoriteAction::Play(1)
        );
        assert_eq!(calls, 1);
        state.current_music = true;
        assert_eq!(
            action(&state, 3, true, &mut calls),
            FavoriteAction::AlreadyPlaying
        );
        assert_eq!(calls, 1);
        assert_eq!(
            action(&state, 3, false, &mut calls),
            FavoriteAction::Play(1)
        );
        assert_eq!(calls, 2);
        // an invalid random number stays inside the list
        assert_eq!(
            state.favorite_action(3, false, |_| 5),
            FavoriteAction::Play(2)
        );
    }

    #[test]
    fn songs_come_from_theme_then_user_then_es() {
        let folder = std::env::temp_dir().join(format!("es-core-audio-{}", std::process::id()));
        let theme = folder.join("theme");
        let user = folder.join("user");
        let es = folder.join("es");
        for (dir, file) in [(&theme, "theme.ogg"), (&user, "user.ogg"), (&es, "es.ogg")] {
            std::fs::create_dir_all(dir).unwrap();
            std::fs::write(dir.join(file), "").unwrap();
        }
        let bytes = |path: &std::path::Path| path.to_str().unwrap().as_bytes().to_vec();
        let (theme, user, es) = (bytes(&theme), bytes(&user), bytes(&es));

        let mut state = audio();
        let mut music = Music::default();
        assert!(state.find_songs(&mut music, &user, &es, false, None));
        assert_eq!(state.current_theme_music_directory, b"");
        state.current_theme_music_directory = theme.clone();
        assert!(state.find_songs(&mut music, &user, &es, false, None));
        // the theme has a song, so it is chosen before the user and ES
        let mut expected = theme.clone();
        expected.push(std::path::MAIN_SEPARATOR as u8);
        expected.extend(b"theme.ogg");
        assert_eq!(music.choose(|_| 0), Some(expected.as_slice()));

        state.current_theme_music_directory = folder
            .join("empty")
            .join("x")
            .to_str()
            .unwrap()
            .as_bytes()
            .to_vec();
        assert!(state.find_songs(&mut music, &user, &es, false, None));
        let mut expected = user.clone();
        expected.push(std::path::MAIN_SEPARATOR as u8);
        expected.extend(b"user.ogg");
        assert_eq!(music.choose(|_| 0), Some(expected.as_slice()));

        let empty = folder.join("missing");
        let empty = bytes(&empty);
        assert!(!state.find_songs(&mut music, &empty, &empty, false, None));
        assert!(!state.find_songs(&mut music, &[], &[], false, None));
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn songs_can_be_filtered_by_system() {
        let folder = std::env::temp_dir().join(format!("es-core-audio-sys-{}", std::process::id()));
        for (sub, file) in [("snes", "a.ogg"), ("nes", "b.ogg")] {
            let dir = folder.join(sub);
            std::fs::create_dir_all(&dir).unwrap();
            std::fs::write(dir.join(file), "").unwrap();
        }
        let path = folder.to_str().unwrap().as_bytes().to_vec();
        let mut state = audio();
        state.system_name = b"snes".to_vec();
        let mut music = Music::default();
        assert!(state.find_songs(&mut music, &[], &path, true, None));
        assert_eq!(music.count(), 1);
        let mut expected = path.clone();
        expected.push(std::path::MAIN_SEPARATOR as u8);
        expected.extend(b"snes");
        expected.push(std::path::MAIN_SEPARATOR as u8);
        expected.extend(b"a.ogg");
        assert_eq!(music.choose(|_| 0), Some(expected.as_slice()));
        assert!(state.find_songs(&mut music, &[], &path, false, None));
        assert_eq!(music.count(), 2);
        std::fs::remove_dir_all(folder).unwrap();
    }

    #[test]
    fn favorite_folder_falls_back_on_es() {
        assert_eq!(favorite_music_folder(b"/user", b"/es"), b"/user");
        assert_eq!(favorite_music_folder(b"", b"/es"), b"/es");
        assert_eq!(favorite_music_folder(b"", b""), b"");
    }

    #[test]
    fn voices_drop_the_oldest_and_wrap_ids() {
        let mut voices = Voices::new();
        for id in 1..=16 {
            let added = voices.add();
            assert_eq!(added.id, id);
            assert!(!added.dropped_oldest);
            assert!(voices.is_playing(id));
        }
        let added = voices.add();
        assert_eq!(
            added,
            VoiceAdded {
                id: 17,
                dropped_oldest: true
            }
        );
        assert!(!voices.is_playing(1));
        assert!(voices.is_playing(17));
        assert!(voices.is_playing(16));

        let removed = voices.stop(2);
        assert_eq!(removed, 1 << 0);
        assert!(!voices.is_playing(2));
        assert_eq!(voices.stop(2), 0);

        let mut voices = Voices::new();
        voices.next_id = i32::MAX;
        assert_eq!(voices.add().id, i32::MAX);
        assert_eq!(voices.add().id, 1);

        // two voices can share an id after the wrap; stopping removes both
        let mut voices = Voices::new();
        voices.slots.push(VoiceSlot { id: 7, position: 0 });
        voices.slots.push(VoiceSlot { id: 8, position: 0 });
        voices.slots.push(VoiceSlot { id: 7, position: 0 });
        assert_eq!(voices.stop(7), 0b101);

        let mut voices = Voices::new();
        assert_eq!(voices.stop(1), 0);
        voices.clear();
        assert!(!voices.is_playing(1));
        assert_eq!(voices.add().id, 1);
    }

    #[test]
    fn voices_mix_and_report_survivors() {
        let mut voices = Voices::new();
        voices.add();
        voices.add();
        let first = [1.0f32; 4];
        let second = [2.0f32; 8];
        let mut out = [0.0f32; 4];
        let kept = voices.mix(&mut out, &[&first, &second]);
        assert_eq!(out, [3.0f32; 4]);
        assert_eq!(kept, 0b10);
        assert!(!voices.is_playing(1));
        assert!(voices.is_playing(2));

        let mut out = [0.0f32; 4];
        let kept = voices.mix(&mut out, &[&second]);
        assert_eq!(out, [2.0f32; 4]);
        assert_eq!(kept, 0);
        assert!(!voices.is_playing(2));
        assert_eq!(voices.stop(2), 0);
    }

    #[test]
    fn music_mix_end_decisions() {
        assert_eq!(
            music_mix_end(false, false, 5, 5, 10),
            MusicMixEnd {
                destroy: false,
                finished: false
            }
        );
        assert_eq!(
            music_mix_end(true, false, 5, 5, 10),
            MusicMixEnd {
                destroy: true,
                finished: false
            }
        );
        assert_eq!(
            music_mix_end(false, true, 5, 5, 0),
            MusicMixEnd {
                destroy: false,
                finished: false
            }
        );
        assert_eq!(
            music_mix_end(false, true, 4, 5, 0),
            MusicMixEnd {
                destroy: true,
                finished: true
            }
        );
        assert_eq!(
            music_mix_end(false, true, 4, 5, 1),
            MusicMixEnd {
                destroy: false,
                finished: false
            }
        );
        assert_eq!(
            music_mix_end(true, true, 4, 5, 0),
            MusicMixEnd {
                destroy: true,
                finished: false
            }
        );
    }

    #[test]
    fn decoders_are_tried_in_order() {
        assert_eq!(decoder_order(b"a.mp3"), [Mp3, Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"a.MP3"), [Mp3, Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"a.ogg"), [Vorbis, Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"a.oga"), [Vorbis, Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"a.flac"), [Flac, Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"a.wav"), [Wav, Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"a.txt"), [Wav, Vorbis, Flac, Mp3]);
        assert_eq!(decoder_order(b"noext"), [Wav, Vorbis, Flac, Mp3]);
    }

    #[test]
    fn volume_bounds_and_conversions() {
        assert_eq!([-10, 0, 1, 100, 101].map(clamp_volume), [0, 0, 1, 100, 100]);
        assert_eq!(alsa_percent(0, 0, 100), 0);
        assert_eq!(alsa_percent(-5, 0, 100), 0);
        assert_eq!(alsa_percent(50, 0, 100), 50);
        assert_eq!(alsa_percent(1, 0, 3), 33);
        assert_eq!(alsa_percent(2, 0, 3), 67);
        assert_eq!(alsa_percent(100, 0, 100), 100);
        assert_eq!(alsa_percent(101, 0, 100), 100);
        assert_eq!(alsa_percent(0, -10, 10), 50);
        assert_eq!(alsa_percent(10, -10, 10), 100);
        assert_eq!(alsa_raw(0, 0, 100), 0);
        assert_eq!(alsa_raw(50, 0, 100), 50);
        assert_eq!(alsa_raw(100, 0, 100), 100);
        assert_eq!(alsa_raw(50, -10, 10), 0);
        assert_eq!(alsa_raw(-1, 0, 100), 0);
        assert_eq!(alsa_raw(101, 0, 100), 100);
        assert_eq!(pulse_percent(0), 0);
        assert_eq!(pulse_percent(PULSE_VOLUME_NORM), 100);
        assert_eq!(pulse_percent(PULSE_VOLUME_NORM / 2), 50);
        assert_eq!(pulse_volume(0), 0);
        assert_eq!(pulse_volume(50), 32768);
        assert_eq!(pulse_volume(100), 65536);
        assert_eq!(pulse_volume(42), 27525);
        assert_eq!(initial_pulse_volume(b""), 100);
        assert_eq!(initial_pulse_volume(b"42"), 42);
        assert_eq!(initial_pulse_volume(b" 7 extra"), 7);
        assert_eq!(initial_pulse_volume(b"abc"), 0);
        assert!(mixer_control_usable(true, true));
        assert!(!mixer_control_usable(true, false));
        assert!(!mixer_control_usable(false, true));
        assert_eq!(&*setting_override(b"Master", b""), b"Master");
        assert_eq!(&*setting_override(b"Master", b"PCM"), b"PCM");
    }

    #[test]
    fn sound_state_rules() {
        let mut sound = SoundState::new();
        assert_eq!(sound.path(), b"");
        assert_eq!(sound.channel(), -1);
        let called = Cell::new(false);
        assert!(!sound.should_load(
            true,
            |_| {
                called.set(true);
                true
            },
            true
        ));
        assert!(!called.get());
        sound.set_path(b"/s.ogg");
        assert!(!sound.should_load(
            false,
            |_| {
                called.set(true);
                true
            },
            true
        ));
        assert!(!called.get());
        assert!(sound.should_load(
            true,
            |path| {
                called.set(true);
                assert_eq!(path, b"/s.ogg");
                true
            },
            true
        ));
        assert!(called.get());
        assert!(!sound.should_load(true, |_| true, false));
        assert!(!sound.should_load(true, |_| false, true));
        assert!(sound.can_play(true, true));
        assert!(!sound.can_play(false, true));
        assert!(!sound.can_play(true, false));
        assert!(!sound.is_playing(|_| panic!("not checked")));
        assert_eq!(sound.take_channel(), None);
        assert_eq!(sound.channel(), -1);
        sound.set_channel(5);
        assert!(sound.is_playing(|channel| {
            assert_eq!(channel, 5);
            true
        }));
        assert!(!sound.is_playing(|_| false));
        assert_eq!(sound.take_channel(), Some(5));
        assert_eq!(sound.take_channel(), None);
        assert_eq!(sound.channel(), -1);
    }

    #[test]
    fn screen_reader_language_from_environment() {
        assert_eq!(
            env_language(Some(b"fr_FR.UTF-8"), Some(b"en_US")),
            Some(b"fr_FR.UTF-8".as_slice())
        );
        assert_eq!(
            env_language(Some(b"fr"), Some(b"en_US")),
            Some(b"en_US".as_slice())
        );
        assert_eq!(
            env_language(None, Some(b"en_US")),
            Some(b"en_US".as_slice())
        );
        assert_eq!(env_language(Some(b""), Some(b"en")), None);
        assert_eq!(env_language(None, None), None);
    }

    #[test]
    fn screen_reader_init_and_deinit() {
        let mut tts = TtsState::new();
        let mut count = 0;
        let mut voice = None;
        tts.init(
            &mut || {
                count += 1;
                true
            },
            || (Some(b"fr_FR.UTF-8".to_vec()), Some(b"en_US".to_vec())),
            &mut |language, voice_name| {
                voice = Some((language.to_vec(), voice_name.to_vec()));
            },
        );
        assert_eq!(count, 1);
        assert!(tts.is_available() && tts.is_initialized());
        assert!(!tts.is_enabled());
        assert_eq!(voice, Some((b"fr_FR.UTF-8".to_vec(), b"french".to_vec())));
        // already initialized: nothing happens
        let mut set = false;
        tts.init(
            &mut || {
                count += 1;
                true
            },
            || panic!("environment must not be read when initialized"),
            &mut |_, _| set = true,
        );
        assert_eq!(count, 1);
        assert!(!set);

        // failed init stays unavailable and uninitialized
        let mut failed = TtsState::new();
        failed.init(
            &mut || false,
            || panic!("environment must not be read when unavailable"),
            &mut |_, _| panic!("no language when unavailable"),
        );
        assert!(!failed.is_available() && !failed.is_initialized());

        let mut terminated = 0;
        tts.deinit(&mut || terminated += 1);
        assert_eq!(terminated, 1);
        assert!(!tts.is_initialized() && !tts.is_enabled());
        assert!(tts.is_available());
        tts.deinit(&mut || terminated += 1);
        assert_eq!(terminated, 1);
    }

    #[test]
    fn screen_reader_enable_and_toggle() {
        let mut tts = TtsState::new();
        let log = RefCell::new(Vec::<&str>::new());
        let init_works = Cell::new(true);
        let run = |tts: &mut TtsState, value, play_say| {
            let mut initialize = || {
                log.borrow_mut().push("init");
                init_works.get()
            };
            let mut set_voice = |_: &[u8], _: &[u8]| log.borrow_mut().push("voice");
            let mut terminate = || log.borrow_mut().push("terminate");
            let mut say = |enabled: bool| {
                log.borrow_mut()
                    .push(if enabled { "say-on" } else { "say-off" });
            };
            tts.enable(
                value,
                play_say,
                &mut initialize,
                || (Some(b"fr_FR.UTF-8".to_vec()), None),
                &mut set_voice,
                &mut terminate,
                &mut say,
            );
        };

        // enable with say: initialize, set voice, say enabled, stay on
        run(&mut tts, true, true);
        assert_eq!(&*log.borrow(), &["init", "voice", "say-on"]);
        assert!(tts.is_available() && tts.is_initialized() && tts.is_enabled());
        assert!(!tts.toggle_target());

        // enabling again does nothing
        log.borrow_mut().clear();
        run(&mut tts, true, true);
        assert!(log.borrow().is_empty());

        // disable with say: force on already, say disabled, then deinitialize
        log.borrow_mut().clear();
        run(&mut tts, false, true);
        assert_eq!(&*log.borrow(), &["say-off", "terminate"]);
        assert!(!tts.is_enabled() && !tts.is_initialized());
        assert!(tts.is_available());
        assert!(tts.toggle_target());

        // disabling again while uninitialized does nothing
        log.borrow_mut().clear();
        run(&mut tts, false, true);
        assert!(log.borrow().is_empty());

        // enabling without saying keeps init/voice but no message
        log.borrow_mut().clear();
        run(&mut tts, true, false);
        assert_eq!(&*log.borrow(), &["init", "voice"]);
        assert!(tts.is_enabled());
        log.borrow_mut().clear();
        run(&mut tts, false, false);
        assert_eq!(&*log.borrow(), &["terminate"]);
        assert!(!tts.is_enabled() && !tts.is_initialized());

        // a failed initialization leaves it off
        log.borrow_mut().clear();
        init_works.set(false);
        run(&mut tts, true, true);
        assert_eq!(&*log.borrow(), &["init"]);
        assert!(!tts.is_available() && !tts.is_initialized() && !tts.is_enabled());
    }

    #[test]
    fn disabling_unused_initialized_screen_reader_terminates() {
        let mut tts = TtsState::new();
        tts.init(&mut || true, || (None, None), &mut |_: &[u8], _: &[u8]| {
            panic!("no language")
        });
        assert!(tts.is_initialized() && !tts.is_enabled());
        let mut terminated = 0;
        let mut said = false;
        tts.enable(
            false,
            true,
            &mut || panic!("already initialized"),
            || panic!("environment must not be read"),
            &mut |_: &[u8], _: &[u8]| panic!("already initialized"),
            &mut || terminated += 1,
            &mut |_| said = true,
        );
        assert_eq!(terminated, 1);
        assert!(!said);
        assert!(!tts.is_initialized());
        assert!(tts.is_available());
    }

    #[test]
    fn screen_reader_say_without_playing_does_not_cancel() {
        let mut tts = TtsState::new();
        tts.is_available = true;
        tts.enabled = true;
        let log = RefCell::new(Vec::<&str>::new());
        tts.say(
            b"hello",
            false,
            None,
            &mut |_: &[u8], _: &[u8]| panic!("no voice"),
            &mut || {
                log.borrow_mut().push("playing?");
                false
            },
            &mut || log.borrow_mut().push("cancel"),
            &mut |_: &[u8]| log.borrow_mut().push("synth"),
        );
        assert_eq!(&*log.borrow(), &["playing?", "synth"]);
    }

    #[test]
    fn screen_reader_say_decisions() {
        let mut tts = TtsState::new();
        let log = RefCell::new(Vec::<&str>::new());
        let say = |tts: &mut TtsState, text: &[u8], expand, lang: &[u8]| {
            let mut set_voice = |language: &[u8], voice: &[u8]| {
                assert!(
                    (language == b"fr_FR" && voice == b"french")
                        || (language == b"ja_JP" && voice == b"default")
                );
                log.borrow_mut().push("voice");
            };
            let mut is_playing = || {
                log.borrow_mut().push("playing?");
                true
            };
            let mut cancel = || log.borrow_mut().push("cancel");
            let mut synth = |value: &[u8]| {
                assert!(value == b"hello" || value == b"");
                log.borrow_mut().push("synth");
            };
            tts.say(
                text,
                expand,
                Some(lang),
                &mut set_voice,
                &mut is_playing,
                &mut cancel,
                &mut synth,
            );
        };

        // unavailable: nothing at all
        say(&mut tts, b"hello", false, b"fr_FR");
        assert!(log.borrow().is_empty());
        tts.is_available = true;
        say(&mut tts, b"hello", false, b"fr_FR");
        assert!(log.borrow().is_empty());
        tts.enabled = true;
        log.borrow_mut().clear();
        say(&mut tts, b"", false, b"fr_FR");
        assert!(log.borrow().is_empty());

        // language, cancel and synth in that order
        say(&mut tts, b"hello", false, b"fr_FR");
        assert_eq!(&*log.borrow(), &["voice", "playing?", "cancel", "synth"]);

        // expand does not ask whether it plays
        log.borrow_mut().clear();
        say(&mut tts, b"hello", true, b"");
        assert_eq!(&*log.borrow(), &["synth"]);

        // a language with no voice is still set as the default voice
        log.borrow_mut().clear();
        say(&mut tts, b"hello", true, b"ja_JP");
        assert_eq!(&*log.borrow(), &["voice", "synth"]);
    }
}
