//! The rules of the sound of ES: background music, mixer voices, volumes, sound effects and screen reader.

use crate::disk::cache;
use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::core_audio::{
    self, AudioState, FavoriteAction, MusicEnd, PlaylistAction, PlaylistRequest, SoundState,
    StopMusic, TtsState, Voices,
};
use es_utils::music::Music;
use es_utils::os::OsStringExt;
use std::ffi::c_void;

/// The samples to play, that C++ lends for the time of the call.
///
/// # Safety
/// `samples` points to `count` samples that nothing else uses during `'a`.
unsafe fn output<'a>(samples: *mut f32, count: usize) -> &'a mut [f32] {
    if count == 0 {
        return &mut [];
    }
    // SAFETY: guaranteed by the caller
    unsafe { std::slice::from_raw_parts_mut(samples, count) }
}

#[no_mangle]
pub extern "C" fn es_audio_state_new() -> *mut AudioState {
    Box::into_raw(Box::new(AudioState::new()))
}

/// # Safety
/// `state` comes from `es_audio_state_new`, and nothing uses it any more.
#[no_mangle]
pub unsafe extern "C" fn es_audio_state_free(state: *mut AudioState) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_audio_reset_for_init(state: &mut AudioState) {
    state.reset_for_init();
}

#[no_mangle]
pub extern "C" fn es_audio_set_initialized(state: &mut AudioState, initialized: bool) {
    state.set_initialized(initialized);
}

#[no_mangle]
pub extern "C" fn es_audio_is_initialized(state: &AudioState) -> bool {
    state.is_initialized()
}

#[no_mangle]
pub extern "C" fn es_audio_music_volume(state: &AudioState) -> f32 {
    state.music_volume()
}

#[no_mangle]
pub extern "C" fn es_audio_set_music_volume(state: &mut AudioState, volume: f32) {
    state.set_music_volume(volume);
}

/// Changes the volume after some milliseconds. False when it stays the same.
#[no_mangle]
pub extern "C" fn es_audio_update_volume(
    state: &mut AudioState,
    loudest: i32,
    milliseconds: i32,
) -> bool {
    state.update_volume(loudest, milliseconds)
}

#[no_mangle]
pub extern "C" fn es_audio_set_video_playing(
    state: &mut AudioState,
    playing: bool,
    background_music: bool,
    video_lowers_music: bool,
    video_audio: bool,
) {
    state.set_video_playing(playing, background_music, video_lowers_music, video_audio);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_audio_play_song(state: &mut AudioState, song: Text) {
    // SAFETY: guaranteed by the caller
    state.play_song(unsafe { song.get() });
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_current_song(
    state: &AudioState,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(state.current_song()) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_current_music_path(
    state: &AudioState,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(state.current_music_path()) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_playing_theme_song(
    state: &AudioState,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(state.playing_theme_song()) }
}

#[no_mangle]
pub extern "C" fn es_audio_song_name_changed(state: &AudioState) -> bool {
    state.song_name_changed()
}

#[no_mangle]
pub extern "C" fn es_audio_reset_song_name_changed(state: &mut AudioState) {
    state.reset_song_name_changed();
}

#[no_mangle]
pub extern "C" fn es_audio_is_song_playing(state: &AudioState) -> bool {
    state.is_song_playing()
}

/// What stopping the music does: 0 nothing, 1 stop, 2 fade out during `fade_ms`.
#[repr(C)]
pub struct StopMusicPlan {
    pub action: u8,
    pub fade_ms: i32,
}

#[no_mangle]
pub extern "C" fn es_audio_stop_music(state: &mut AudioState, fade_out: bool) -> StopMusicPlan {
    match state.stop_music(fade_out) {
        StopMusic::None => StopMusicPlan {
            action: 0,
            fade_ms: 0,
        },
        StopMusic::Stop => StopMusicPlan {
            action: 1,
            fade_ms: 0,
        },
        StopMusic::FadeOut(fade_ms) => StopMusicPlan { action: 2, fade_ms },
    }
}

#[no_mangle]
pub extern "C" fn es_audio_play_music_plan(
    state: &mut AudioState,
    background_music: bool,
) -> core_audio::PlayMusicPlan {
    state.play_music_plan(background_music)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_audio_music_started(state: &mut AudioState, path: Text) {
    // SAFETY: guaranteed by the caller
    state.music_started(unsafe { path.get() });
}

/// What happens after the music reached its end: 0 nothing, 1 replay the theme sound, 2 play a random song.
#[no_mangle]
pub extern "C" fn es_audio_music_finished(state: &mut AudioState, background_music: bool) -> u8 {
    match state.music_finished(background_music) {
        MusicEnd::None => 0,
        MusicEnd::ReplayTheme => 1,
        MusicEnd::PlayRandom => 2,
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_audio_change_playlist_start(
    state: &mut AudioState,
    system_folder: Text,
    force: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    state.change_playlist_start(unsafe { system_folder.get() }, force)
}

/// What a change of playlist asks to play: 0 nothing, 1 the same song, 2 the theme sound, 3 a random song.
///
/// # Safety
/// The two optional texts are valid when they are given, and the callbacks accept `context`, `out` and `append`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_audio_choose_playlist(
    state: &mut AudioState,
    force: bool,
    theme_music: bool,
    per_system: bool,
    directory_path: Option<&Text>,
    bgsound_path: Option<&Text>,
    context: *mut c_void,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
    canonical: unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append),
) -> u8 {
    // SAFETY: guaranteed by the caller
    let (directory_path, bgsound_path) = unsafe {
        (
            directory_path.map(|text| text.get()),
            bgsound_path.map(|text| text.get()),
        )
    };
    let request = PlaylistRequest {
        force,
        theme_music,
        per_system,
        directory_path,
        bgsound_path,
    };
    let exists = |path: &[u8]| {
        // SAFETY: guaranteed by the caller
        unsafe { exists(context, path.into()) }
    };
    let canonical = |path: &[u8]| {
        let mut result = Vec::new();
        // SAFETY: guaranteed by the caller; `append_to_vec` accepts a pointer to a `Vec<u8>`
        unsafe {
            canonical(
                context,
                path.into(),
                std::ptr::addr_of_mut!(result).cast::<c_void>(),
                crate::text::append_to_vec,
            );
        }
        result
    };
    match state.choose_playlist(&request, exists, canonical) {
        PlaylistAction::None => 0,
        PlaylistAction::SameSong => 1,
        PlaylistAction::PlayTheme => 2,
        PlaylistAction::PlayRandom => 3,
    }
}

/// Whether a random song may replace the current one.
#[no_mangle]
pub extern "C" fn es_audio_random_allowed(state: &AudioState, continue_if_playing: bool) -> bool {
    state.random_allowed(continue_if_playing)
}

/// Whether another random song may be tried after one could not be played.
#[no_mangle]
pub extern "C" fn es_audio_random_retry(state: &AudioState) -> bool {
    state.random_retry()
}

#[repr(C)]
pub struct FavoriteChoice {
    pub action: u8,
    pub index: usize,
}

/// What to play among the favorites: 0 none and turn them off, 1 a song is already playing, 2 play `index`.
///
/// # Safety
/// `random` gives a number below the one it receives.
#[no_mangle]
pub unsafe extern "C" fn es_audio_favorite_action(
    state: &AudioState,
    count: usize,
    continue_if_playing: bool,
    random: unsafe extern "C" fn(i32) -> i32,
) -> FavoriteChoice {
    let action = state.favorite_action(count, continue_if_playing, |max| {
        #[allow(clippy::cast_possible_truncation, clippy::cast_sign_loss)]
        let index = {
            // SAFETY: guaranteed by the caller
            unsafe { random(max as i32) }
        } as usize;
        index
    });
    match action {
        FavoriteAction::Disabled => FavoriteChoice {
            action: 0,
            index: 0,
        },
        FavoriteAction::AlreadyPlaying => FavoriteChoice {
            action: 1,
            index: 0,
        },
        FavoriteAction::Play(index) => FavoriteChoice { action: 2, index },
    }
}

/// # Safety
/// `song` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_song_started(
    state: &mut AudioState,
    music: &mut Music,
    song: Text,
    count: usize,
) {
    // SAFETY: guaranteed by the caller
    state.song_started(unsafe { song.get() }, count, music);
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_audio_find_songs(
    state: &mut AudioState,
    music: &mut Music,
    user_music_path: Text,
    es_music_path: Text,
    per_system: bool,
    use_cache: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (user, es) = unsafe { (user_music_path.get(), es_music_path.get()) };
    state.find_songs(music, user, es, per_system, use_cache.then(cache))
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_favorite_folder(
    user_music_path: Text,
    es_music_path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (user, es) = unsafe { (user_music_path.get(), es_music_path.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(core_audio::favorite_music_folder(user, es)) }
}

// Mixer voices

#[no_mangle]
pub extern "C" fn es_audio_voices_new() -> *mut Voices {
    Box::into_raw(Box::new(Voices::new()))
}

/// # Safety
/// `voices` comes from `es_audio_voices_new`, and nothing uses it any more.
#[no_mangle]
pub unsafe extern "C" fn es_audio_voices_free(voices: *mut Voices) {
    if !voices.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(voices) });
    }
}

#[no_mangle]
pub extern "C" fn es_audio_voices_clear(voices: &mut Voices) {
    voices.clear();
}

#[no_mangle]
pub extern "C" fn es_audio_voice_add(voices: &mut Voices) -> core_audio::VoiceAdded {
    voices.add()
}

#[no_mangle]
pub extern "C" fn es_audio_voice_is_playing(voices: &Voices, id: i32) -> bool {
    voices.is_playing(id)
}

#[no_mangle]
pub extern "C" fn es_audio_voice_stop(voices: &mut Voices, id: i32) -> u32 {
    voices.stop(id)
}

/// Adds every voice to `out`, one after the other. The bits tell which places are still playing.
///
/// # Safety
/// `out` points to `count` samples, and `sounds` points to `count_sounds` valid sample lists. Nothing is changed by
/// the callback except `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_voices_mix(
    voices: &mut Voices,
    out: *mut f32,
    count: usize,
    sounds: List<List<f32>>,
) -> u32 {
    // SAFETY: guaranteed by the caller
    let out = unsafe { output(out, count) };
    // SAFETY: guaranteed by the caller
    let sounds = unsafe { sounds.get() };
    let mut slices: [&[f32]; core_audio::MAX_VOICES] = [&[]; core_audio::MAX_VOICES];
    let mut slices_count = 0;
    for sound in sounds.iter().take(core_audio::MAX_VOICES) {
        // SAFETY: guaranteed by the caller
        slices[slices_count] = unsafe { sound.get() };
        slices_count += 1;
    }
    voices.mix(out, &slices[..slices_count])
}

#[no_mangle]
pub extern "C" fn es_audio_music_mix_end(
    faded_out: bool,
    decoder_done: bool,
    got_frames: i32,
    frames: i32,
    available: i32,
) -> core_audio::MusicMixEnd {
    core_audio::music_mix_end(faded_out, decoder_done, got_frames, frames, available)
}

// Decoders

/// The decoders to try for a path, as `DecoderKind` numbers, in order. Returns how many were written.
///
/// # Safety
/// The path is valid, and `out` points to `capacity` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_audio_decoder_order(
    path: Text,
    out: *mut u8,
    capacity: usize,
) -> usize {
    // SAFETY: guaranteed by the caller
    let order = core_audio::decoder_order(unsafe { path.get() });
    let count = order.len().min(capacity);
    for (place, kind) in order.iter().take(count).enumerate() {
        // SAFETY: guaranteed by the caller
        unsafe { *out.add(place) = *kind as u8 };
    }
    count
}

// Volumes

#[no_mangle]
pub extern "C" fn es_audio_clamp_volume(volume: i32) -> i32 {
    core_audio::clamp_volume(volume)
}

#[no_mangle]
pub extern "C" fn es_audio_alsa_percent(raw: i64, min: i64, max: i64) -> i32 {
    core_audio::alsa_percent(raw, min, max)
}

#[no_mangle]
pub extern "C" fn es_audio_alsa_raw(volume: i32, min: i64, max: i64) -> i64 {
    core_audio::alsa_raw(volume, min, max)
}

#[no_mangle]
pub extern "C" fn es_audio_pulse_percent(raw: u32) -> i32 {
    core_audio::pulse_percent(raw)
}

#[no_mangle]
pub extern "C" fn es_audio_pulse_volume(volume: i32) -> u32 {
    core_audio::pulse_volume(volume)
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_audio_initial_pulse_volume(value: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    core_audio::initial_pulse_volume(unsafe { value.get() })
}

#[no_mangle]
pub extern "C" fn es_audio_mixer_control_usable(
    has_playback_volume: bool,
    is_active: bool,
) -> bool {
    core_audio::mixer_control_usable(has_playback_volume, is_active)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_setting_override(
    current: Text,
    setting: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (current, setting) = unsafe { (current.get(), setting.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&core_audio::setting_override(current, setting)) }
}

// Sounds

#[no_mangle]
pub extern "C" fn es_audio_sound_new() -> *mut SoundState {
    Box::into_raw(Box::new(SoundState::new()))
}

/// # Safety
/// `sound` comes from `es_audio_sound_new`, and nothing uses it any more.
#[no_mangle]
pub unsafe extern "C" fn es_audio_sound_free(sound: *mut SoundState) {
    if !sound.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(sound) });
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_audio_sound_set_path(sound: &mut SoundState, path: Text) {
    // SAFETY: guaranteed by the caller
    sound.set_path(unsafe { path.get() });
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_sound_path(sound: &SoundState, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(sound.path()) }
}

/// Whether the sound has to be loaded.
///
/// # Safety
/// `exists` accepts `context` and a text valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_audio_sound_should_load(
    sound: &SoundState,
    audio_initialized: bool,
    enable_sounds: bool,
    context: *mut c_void,
    exists: unsafe extern "C" fn(*mut c_void, Text) -> bool,
) -> bool {
    sound.should_load(
        audio_initialized,
        |path| {
            // SAFETY: guaranteed by the caller
            unsafe { exists(context, path.into()) }
        },
        enable_sounds,
    )
}

#[no_mangle]
pub extern "C" fn es_audio_sound_can_play(
    sound: &SoundState,
    has_sample: bool,
    enable_sounds: bool,
) -> bool {
    sound.can_play(has_sample, enable_sounds)
}

#[no_mangle]
pub extern "C" fn es_audio_sound_channel(sound: &SoundState) -> i32 {
    sound.channel()
}

#[no_mangle]
pub extern "C" fn es_audio_sound_set_channel(sound: &mut SoundState, channel: i32) {
    sound.set_channel(channel);
}

/// Whether the voice of the sound is playing. `voice_playing` is only asked when there is a voice.
///
/// # Safety
/// `voice_playing` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_sound_is_playing(
    sound: &SoundState,
    context: *mut c_void,
    voice_playing: unsafe extern "C" fn(*mut c_void, i32) -> bool,
) -> bool {
    sound.is_playing(|channel| {
        // SAFETY: guaranteed by the caller
        unsafe { voice_playing(context, channel) }
    })
}

/// The channel to stop, or a negative number when the sound is not playing.
#[no_mangle]
pub extern "C" fn es_audio_sound_take_channel(sound: &mut SoundState) -> i32 {
    if sound.channel() < 0 {
        sound.channel()
    } else {
        sound.take_channel().unwrap_or(-1)
    }
}

// Screen reader

type TtsInitialize = unsafe extern "C" fn(*mut c_void) -> bool;
type TtsSetVoice = unsafe extern "C" fn(*mut c_void, Text, Text);
type TtsTerminate = unsafe extern "C" fn(*mut c_void);
type TtsSayMessage = unsafe extern "C" fn(*mut c_void, bool);
type TtsIsPlaying = unsafe extern "C" fn(*mut c_void) -> bool;
type TtsCancel = unsafe extern "C" fn(*mut c_void);
type TtsSynth = unsafe extern "C" fn(*mut c_void, Text);

fn environment_language() -> (Option<Vec<u8>>, Option<Vec<u8>>) {
    (
        std::env::var_os("LANGUAGE").map(OsStringExt::into_vec),
        std::env::var_os("LANG").map(OsStringExt::into_vec),
    )
}

#[no_mangle]
pub extern "C" fn es_audio_tts_new() -> *mut TtsState {
    Box::into_raw(Box::new(TtsState::new()))
}

/// # Safety
/// `tts` comes from `es_audio_tts_new`, and nothing uses it any more.
#[no_mangle]
pub unsafe extern "C" fn es_audio_tts_free(tts: *mut TtsState) {
    if !tts.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(tts) });
    }
}

#[no_mangle]
pub extern "C" fn es_audio_tts_available(tts: &TtsState) -> bool {
    tts.is_available()
}

#[no_mangle]
pub extern "C" fn es_audio_tts_enabled(tts: &TtsState) -> bool {
    tts.is_enabled()
}

#[no_mangle]
pub extern "C" fn es_audio_tts_initialized(tts: &TtsState) -> bool {
    tts.is_initialized()
}

/// Initializes espeak, and gives it the language of the environment. The callbacks may be null.
///
/// # Safety
/// The optional callbacks accept `context`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_tts_init(
    tts: &mut TtsState,
    context: *mut c_void,
    initialize: Option<TtsInitialize>,
    set_voice: Option<TtsSetVoice>,
) {
    let mut initialize = || {
        initialize.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) }
        })
    };
    let mut set_voice = |language: &[u8], voice: &[u8]| {
        if let Some(callback) = set_voice {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, language.into(), voice.into()) };
        }
    };
    tts.init(&mut initialize, environment_language, &mut set_voice);
}

/// # Safety
/// The optional callback accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_audio_tts_deinit(
    tts: &mut TtsState,
    context: *mut c_void,
    terminate: Option<TtsTerminate>,
) {
    let mut terminate = || {
        if let Some(callback) = terminate {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) };
        }
    };
    tts.deinit(&mut terminate);
}

/// Turns the screen reader on or off. The callbacks may be null.
///
/// # Safety
/// The optional callbacks accept `context`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_audio_tts_enable(
    tts: &mut TtsState,
    value: bool,
    play_say: bool,
    context: *mut c_void,
    initialize: Option<TtsInitialize>,
    set_voice: Option<TtsSetVoice>,
    terminate: Option<TtsTerminate>,
    say_message: Option<TtsSayMessage>,
) {
    let mut initialize = || {
        initialize.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) }
        })
    };
    let mut set_voice = |language: &[u8], voice: &[u8]| {
        if let Some(callback) = set_voice {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, language.into(), voice.into()) };
        }
    };
    let mut terminate = || {
        if let Some(callback) = terminate {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) };
        }
    };
    let mut say_message = |enabled: bool| {
        if let Some(callback) = say_message {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, enabled) };
        }
    };
    tts.enable(
        value,
        play_say,
        &mut initialize,
        environment_language,
        &mut set_voice,
        &mut terminate,
        &mut say_message,
    );
}

#[no_mangle]
pub extern "C" fn es_audio_tts_toggle_target(tts: &TtsState) -> bool {
    tts.toggle_target()
}

/// Says a text when the screen reader is on. The callbacks may be null.
///
/// # Safety
/// The texts are valid; the optional callbacks accept `context`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_audio_tts_say(
    tts: &mut TtsState,
    text: Text,
    expand: bool,
    language: Text,
    context: *mut c_void,
    set_voice: Option<TtsSetVoice>,
    is_playing: Option<TtsIsPlaying>,
    cancel: Option<TtsCancel>,
    synth: Option<TtsSynth>,
) {
    // SAFETY: guaranteed by the caller
    let (text, language) = unsafe { (text.get(), language.get()) };
    let mut set_voice = |language: &[u8], voice: &[u8]| {
        if let Some(callback) = set_voice {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, language.into(), voice.into()) };
        }
    };
    let mut is_playing = || {
        is_playing.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) }
        })
    };
    let mut cancel = || {
        if let Some(callback) = cancel {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context) };
        }
    };
    let mut synth = |text: &[u8]| {
        if let Some(callback) = synth {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, text.into()) };
        }
    };
    tts.say(
        text,
        expand,
        Some(language),
        &mut set_voice,
        &mut is_playing,
        &mut cancel,
        &mut synth,
    );
}
