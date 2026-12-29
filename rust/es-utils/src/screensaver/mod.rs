//! The screensaver of ES: its states, its fades, the media it picks and what it draws.
//!
//! The C++ classes keep the window, the components and the VLC player. This module owns the state,
//! the timings, the choices and the plans that the classes apply: [`ScreenSaver`] is the state
//! machine and media selection of `SystemScreenSaver`, while [`view::GameSaver`] holds the labels,
//! the date and time, the decorations and the video fade of `GameScreenSaverBase` and its two
//! subclasses.

pub mod media;
pub mod view;

use crate::text;

/// The duration of a fade, in milliseconds.
pub const FADE_TIME: i32 = 500;
/// How often the date and time labels are looked at.
pub const DATE_TIME_UPDATE_INTERVAL: i32 = 100;
/// How long a still screensaver waits before it looks at the input again.
pub const STATIC_SCREENSAVER_POLL_INTERVAL: i32 = 100;

/// The levels of the log that the screensaver writes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Level {
    Error = 0,
    Debug = 1,
}

/// `SystemScreenSaver::STATE`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum State {
    Inactive = 0,
    FadeOutWindow = 1,
    FadeInVideo = 2,
    Active = 3,
}

/// What a start of the screensaver asks C++ to show.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum MediaKind {
    None = 0,
    Video = 1,
    Image = 2,
}

/// Which layer the system screensaver draws.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RenderKind {
    None = 0,
    Video = 1,
    Image = 2,
    Static = 3,
}

/// What `ViewController::get()->getState().viewing` says, reduced to what the screensaver needs.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Viewing {
    Other = 0,
    GameList = 1,
    SystemSelect = 2,
}

/// A system of the game list, with the flags the media selection tests.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct SystemInfo {
    pub id: usize,
    pub is_game_system: bool,
    pub is_collection: bool,
    pub has_image_viewer_platform: bool,
    pub has_ignore_platform: bool,
}

/// A set of decorations, as `GuiMenu::getDecorationsSets` gives it.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct DecorationSet {
    pub name: Vec<u8>,
    pub path: Vec<u8>,
    pub image_url: Vec<u8>,
}

/// What the screensaver asks of the rest of ES. C++ implements it with its settings, its disk, its
/// games, its fonts, its events, its audio and its power saver.
pub trait Host {
    // Settings and configuration
    fn setting_string(&self, name: &[u8]) -> Vec<u8>;
    fn setting_bool(&self, name: &[u8]) -> bool;
    fn setting_int(&self, name: &[u8]) -> i32;
    fn system_conf(&self, name: &[u8]) -> Vec<u8>;

    // Randomness and logs
    fn random(&self, max: i32) -> i32;
    fn log(&self, level: Level, text: &[u8]);

    // Time and language
    fn now(&self) -> i64;
    fn format_time(&self, timestamp: i64, format: &[u8]) -> Vec<u8>;
    fn language(&self) -> Vec<u8>;

    // The disk
    fn exists(&self, path: &[u8]) -> bool;
    fn is_directory(&self, path: &[u8]) -> bool;
    fn is_regular_file(&self, path: &[u8]) -> bool;
    fn dir_content(&self, dir: &[u8], recursive: bool) -> Vec<Vec<u8>>;
    fn read_text(&self, path: &[u8]) -> Vec<u8>;
    fn screenshot_path(&self) -> Vec<u8>;

    // Fonts
    fn menu_font_path(&self) -> Vec<u8>;
    fn letter_height(&self, size: i32, font_path: &[u8]) -> f32;

    // Systems, games and their medias
    fn systems(&self) -> Vec<SystemInfo>;
    fn files_recursive(&self, system: usize) -> Vec<usize>;
    fn game_video_path(&self, game: usize) -> Vec<u8>;
    fn game_image_path(&self, game: usize) -> Vec<u8>;
    fn game_marquee_path(&self, game: usize) -> Vec<u8>;
    fn game_path(&self, game: usize) -> Vec<u8>;
    fn game_name(&self, game: usize) -> Vec<u8>;
    fn game_system_name(&self, game: usize) -> Vec<u8>;
    fn game_system_full_name(&self, game: usize) -> Vec<u8>;
    fn game_source_system_name(&self, game: usize) -> Vec<u8>;
    fn game_source_system_full_name(&self, game: usize) -> Vec<u8>;
    fn game_is_remote(&self, game: usize) -> bool;
    fn decoration_sets(&self, game: usize) -> Vec<DecorationSet>;

    // Events and the window
    fn fire_event(&self, name: &[u8], args: &[&[u8]]);
    fn viewing(&self) -> Viewing;
    fn game_list_cursor(&self) -> Option<usize>;
    fn selected_system_name(&self) -> Vec<u8>;
    fn suspend_supported(&self) -> bool;
    fn suspend(&self);

    // Power saver and audio
    fn power_mode(&self) -> i32;
    fn power_saver_running(&self, running: bool);
    fn audio_deinit(&self);
    fn audio_init(&self);
    fn audio_change_playlist(&self);
    fn audio_play_random_music(&self);
}

/// The cached lists of games that have an image or a video.
#[derive(Clone, Debug, Default)]
pub(crate) struct MediaSelector {
    pub(crate) games_with_images: Vec<usize>,
    pub(crate) games_with_videos: Vec<usize>,
    pub(crate) games_with_videos_loaded: bool,
    pub(crate) games_with_images_loaded: bool,
}

impl MediaSelector {
    fn reset(&mut self) {
        self.games_with_videos_loaded = false;
        self.games_with_images_loaded = false;
        self.games_with_images.clear();
        self.games_with_videos.clear();
    }
}

/// The result of stopping the screensaver.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct StopResult {
    /// The old image screensaver becomes the one that fades out under the new media.
    pub fading_from_image: bool,
}

/// What a start (or a video change) decided.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct StartResult {
    /// `mWindow->cancelScreenSaver()` is called for a suspend that is supported.
    pub cancel_screen_saver: bool,
    pub fading_from_image: bool,
    pub media: MediaKind,
    pub path: Vec<u8>,
}

impl Default for MediaKind {
    fn default() -> Self {
        Self::None
    }
}

/// What one update of the system screensaver did.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Update {
    /// The timer reached the next video or image and a new start ran.
    pub start: Option<StartResult>,
    /// The fade in finished: C++ drops its fading image screensaver.
    pub clear_fading: bool,
}

/// What `renderScreenSaver` draws, in its order.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct RenderPlan {
    pub kind: RenderKind,
    pub draw_video: bool,
    pub video_opacity: u8,
    pub draw_fading_image: bool,
    pub draw_image: bool,
    /// `0x00000000 | opacity`, as the old drawRect passes it.
    pub image_rect_color: u32,
    pub image_opacity: u8,
    pub static_color: u32,
}

impl Default for RenderPlan {
    fn default() -> Self {
        Self {
            kind: RenderKind::None,
            draw_video: false,
            video_opacity: 0,
            draw_fading_image: false,
            draw_image: false,
            image_rect_color: 0,
            image_opacity: 0,
            static_color: 0,
        }
    }
}

/// What `launchGame` does with the current game.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum LaunchDecision {
    Nothing = 0,
    Launch = 1,
    GoToGameList = 2,
}

/// `SystemScreenSaver`: states, fades, timer, media selection and the current game.
pub struct ScreenSaver {
    pub(crate) state: State,
    pub(crate) opacity: f32,
    pub(crate) timer: i32,
    pub(crate) video_change_time: i32,
    pub(crate) current_game: Option<usize>,
    pub(crate) game_name: Vec<u8>,
    pub(crate) system_name: Vec<u8>,
    pub(crate) loading_next: bool,
    pub(crate) has_video: bool,
    pub(crate) has_image: bool,
    pub(crate) has_fading_image: bool,
    pub(crate) media: MediaSelector,
}

impl Default for ScreenSaver {
    fn default() -> Self {
        Self::new()
    }
}

impl ScreenSaver {
    pub fn new() -> Self {
        Self {
            state: State::Inactive,
            opacity: 0.0,
            timer: 0,
            video_change_time: 30_000,
            current_game: None,
            game_name: Vec::new(),
            system_name: Vec::new(),
            loading_next: false,
            has_video: false,
            has_image: false,
            has_fading_image: false,
            media: MediaSelector::default(),
        }
    }

    pub fn state(&self) -> State {
        self.state
    }

    pub fn opacity(&self) -> f32 {
        self.opacity
    }

    pub fn timer(&self) -> i32 {
        self.timer
    }

    pub fn video_change_time(&self) -> i32 {
        self.video_change_time
    }

    pub fn current_game(&self) -> Option<usize> {
        self.current_game
    }

    pub fn game_name(&self) -> &[u8] {
        &self.game_name
    }

    pub fn system_name(&self) -> &[u8] {
        &self.system_name
    }

    pub fn loading_next(&self) -> bool {
        self.loading_next
    }

    pub fn has_video(&self) -> bool {
        self.has_video
    }

    pub fn has_image(&self) -> bool {
        self.has_image
    }

    pub fn has_fading_image(&self) -> bool {
        self.has_fading_image
    }

    pub fn media_count(&self, video: bool) -> usize {
        if video {
            self.media.games_with_videos.len()
        } else {
            self.media.games_with_images.len()
        }
    }

    pub fn media_loaded(&self, video: bool) -> bool {
        if video {
            self.media.games_with_videos_loaded
        } else {
            self.media.games_with_images_loaded
        }
    }

    pub fn reset_counts(&mut self) {
        self.media.reset();
    }

    /// Whether ES may go to sleep: only when no media screensaver is shown.
    pub fn allow_sleep(&self) -> bool {
        !self.has_video && !self.has_image
    }

    pub fn is_active(&self) -> bool {
        self.state != State::Inactive
    }

    /// How long the loop may wait before the next update, in milliseconds.
    pub fn next_update_timeout(&self, host: &impl Host) -> i32 {
        // Fades and video require continuous rendering.
        if self.state != State::Active || self.has_video {
            return 0;
        }

        // Black/dim periodically wake for polling-based input such as lightguns.
        if !self.has_image {
            return STATIC_SCREENSAVER_POLL_INTERVAL;
        }

        // Slideshow: wake for the next image change.
        let mut timeout = self.video_change_time.wrapping_sub(self.timer);
        if timeout < 1 {
            timeout = 1;
        }

        // Without the clock, periodically wake for polling-based input.
        if !host.setting_bool(b"ScreenSaverDateTime") {
            return timeout.min(STATIC_SCREENSAVER_POLL_INTERVAL);
        }

        // Use the existing date/time update cadence.
        timeout.min(DATE_TIME_UPDATE_INTERVAL)
    }

    /// The layer that `renderScreenSaver` draws. `image_has_image` is
    /// `mImageScreensaver->hasImage()`, a loaded texture.
    pub fn render_plan(&self, host: &impl Host, image_has_image: bool) -> RenderPlan {
        let mut plan = RenderPlan::default();
        if self.has_video {
            plan.kind = RenderKind::Video;
            // Only render the video if the state requires it.
            if (self.state as u8) >= (State::FadeInVideo as u8) {
                let faded = 255u32 - u32::from((self.opacity * 255.0) as u8);
                plan.draw_video = true;
                plan.video_opacity = faded as u8;
            }
        } else if self.has_image {
            plan.kind = RenderKind::Image;
            if self.has_fading_image {
                plan.draw_fading_image = true;
            }
            if (self.state as u8) >= (State::FadeInVideo as u8) && image_has_image {
                let faded = 255u32 - u32::from((self.opacity * 255.0) as u8);
                plan.draw_image = true;
                plan.image_opacity = faded as u8;
                plan.image_rect_color = faded;
            }
        } else if self.state != State::Inactive {
            plan.kind = RenderKind::Static;
            let behavior = host.setting_string(b"ScreenSaverBehavior");
            plan.static_color = if behavior == b"dim" {
                0x0000_00A0
            } else {
                0x0000_00FF
            };
        }
        plan
    }

    /// Advances the fades, the timer and the video change.
    pub fn update(&mut self, delta: i32, host: &impl Host) -> Update {
        let mut start = None;
        let mut clear_fading = false;

        if self.state == State::FadeOutWindow {
            self.opacity += delta as f32 / FADE_TIME as f32;
            if self.opacity >= 1.0 {
                self.opacity = 1.0;
                // Update to the next state
                self.state = State::FadeInVideo;
            }
        } else if self.state == State::FadeInVideo {
            self.opacity -= delta as f32 / FADE_TIME as f32;
            if self.opacity <= 0.0 {
                self.opacity = 0.0;
                // Update to the next state
                self.state = State::Active;
                self.has_fading_image = false;
                clear_fading = true;
            }
        } else if self.state == State::Active {
            // Update the timer that swaps the videos
            self.timer = self.timer.wrapping_add(delta);
            if self.timer >= self.video_change_time {
                start = Some(self.next_video(host));
            }
        }

        Update {
            start,
            clear_fading,
        }
    }

    pub fn next_video(&mut self, host: &impl Host) -> StartResult {
        self.loading_next = true;
        self.start(host)
    }

    /// `SystemScreenSaver::startScreenSaver`.
    pub fn start(&mut self, host: &impl Host) -> StartResult {
        let mut behavior = host.setting_string(b"ScreenSaverBehavior");

        // Kept before stopScreenSaver resets it.
        let loading_next = self.loading_next;

        if self.state == State::Inactive {
            host.fire_event(b"screensaver-start", &[&behavior]);
        }

        let stop = self.stop_inner(host);

        if behavior == b"suspend" {
            if host.suspend_supported() {
                host.suspend();

                self.loading_next = false;
                return StartResult {
                    cancel_screen_saver: true,
                    fading_from_image: stop.fading_from_image,
                    media: MediaKind::None,
                    path: Vec::new(),
                };
            } else {
                behavior = b"black".to_vec();
            }
        }

        if !loading_next && host.setting_bool(b"StopMusicOnScreenSaver") {
            host.audio_deinit();
        }

        if behavior == b"random video" {
            self.video_change_time = host.setting_int(b"ScreenSaverSwapVideoTimeout");

            // Configure to fade out the windows, Skip Fading if Instant mode
            self.state = if host.power_mode() == 200 {
                State::Active
            } else {
                State::FadeOutWindow
            };

            if self.state == State::FadeOutWindow {
                self.state = State::FadeInVideo;
                self.opacity = 1.0;
            } else {
                self.opacity = 0.0;
            }

            let mut path;
            if host.setting_bool(b"SlideshowScreenSaverCustomVideoSource") {
                path = self.pick_random_custom_image(host, true);
                // Custom images are not tied to the game list
                self.current_game = None;
            } else {
                // Load a random video
                path = self.pick_random_game_media(host, true);

                let mut retry = 10;
                while retry > 0 && !host.exists(&path) {
                    retry -= 1;
                    path = self.pick_random_game_media(host, true);
                }
            }

            if !path.is_empty() && host.exists(&path) {
                let remaining = self.count_game_list_nodes(host, true);
                let mut message = b"VideoScreenSaver::startScreenSaver ".to_vec();
                message.extend_from_slice(&path);
                message.extend_from_slice(format!(" (remaining: {remaining})").as_bytes());
                host.log(Level::Debug, &message);

                self.has_video = true;
                if let Some(game) = self.current_game {
                    let system = host.game_system_name(game);
                    let game_path = host.game_path(game);
                    let name = host.game_name(game);
                    host.fire_event(b"game-selected", &[&system, &game_path, &name]);
                }

                host.power_saver_running(true);
                self.timer = 0;
                return StartResult {
                    cancel_screen_saver: false,
                    fading_from_image: stop.fading_from_image,
                    media: MediaKind::Video,
                    path,
                };
            }
        } else if behavior == b"slideshow" {
            self.video_change_time = host.setting_int(b"ScreenSaverSwapImageTimeout");

            // Configure to fade out the windows, Skip Fading if Instant mode
            self.state = if host.power_mode() == 200 {
                State::Active
            } else {
                State::FadeOutWindow
            };

            if self.state == State::FadeOutWindow {
                self.state = State::FadeInVideo;
                self.opacity = 1.0;
            } else {
                self.opacity = 0.0;
            }

            // Load a random image
            let path;
            if host.setting_bool(b"SlideshowScreenSaverCustomImageSource") {
                path = self.pick_random_custom_image(host, false);
                // Custom images are not tied to the game list
                self.current_game = None;
            } else {
                path = self.pick_random_game_media(host, false);
            }

            if !path.is_empty() && host.exists(&path) {
                let remaining = self.count_game_list_nodes(host, false);
                let mut message = b"ImageScreenSaver::startScreenSaver ".to_vec();
                message.extend_from_slice(&path);
                message.extend_from_slice(format!(" (remaining: {remaining})").as_bytes());
                host.log(Level::Debug, &message);

                self.has_image = true;
                if let Some(game) = self.current_game {
                    let system = host.game_system_name(game);
                    let game_path = host.game_path(game);
                    let name = host.game_name(game);
                    host.fire_event(b"game-selected", &[&system, &game_path, &name]);
                }

                host.power_saver_running(true);
                self.timer = 0;
                return StartResult {
                    cancel_screen_saver: false,
                    fading_from_image: stop.fading_from_image,
                    media: MediaKind::Image,
                    path,
                };
            }
        }

        // No videos. Just use a standard screensaver
        self.state = State::Active;
        self.current_game = None;
        StartResult {
            cancel_screen_saver: false,
            fading_from_image: stop.fading_from_image,
            media: MediaKind::None,
            path: Vec::new(),
        }
    }

    /// `SystemScreenSaver::stopScreenSaver`.
    pub fn stop(&mut self, host: &impl Host) -> StopResult {
        self.stop_inner(host)
    }

    fn stop_inner(&mut self, host: &impl Host) -> StopResult {
        let is_exiting = !self.loading_next;
        let fading_from_image = self.loading_next && self.has_image;

        // so that we stop the background audio next time, unless we're restarting the screensaver
        self.loading_next = false;

        self.has_video = false;
        self.has_image = false;
        self.has_fading_image = fading_from_image;

        if is_exiting && self.state != State::Inactive {
            host.fire_event(b"screensaver-stop", &[]);

            // the screensaver fired game-selected for its own games, so tell the listeners what is selected again
            match host.viewing() {
                Viewing::GameList => {
                    if let Some(cursor) = host.game_list_cursor() {
                        let system = host.game_source_system_name(cursor);
                        let path = host.game_path(cursor);
                        let name = host.game_name(cursor);
                        host.fire_event(b"game-selected", &[&system, &path, &name]);
                    }
                }
                Viewing::SystemSelect => {
                    let name = host.selected_system_name();
                    host.fire_event(b"system-selected", &[&name]);
                }
                Viewing::Other => {}
            }
        }

        // we need this to loop through different videos
        self.state = State::Inactive;
        host.power_saver_running(false);

        // Exiting screen saver -> Restore sound
        if is_exiting && host.setting_bool(b"StopMusicOnScreenSaver") {
            host.audio_init();

            if host.setting_bool(b"audio.bgmusic") {
                match host.viewing() {
                    Viewing::GameList | Viewing::SystemSelect => {
                        host.audio_change_playlist();
                    }
                    Viewing::Other => {
                        host.audio_play_random_music();
                    }
                }
            }
        }

        StopResult { fading_from_image }
    }

    /// What `launchGame` does, given the current game and the settings.
    pub fn launch_decision(&self, host: &impl Host) -> LaunchDecision {
        let Some(game) = self.current_game else {
            return LaunchDecision::Nothing;
        };
        if host.setting_bool(b"ScreenSaverControls") && !host.game_is_remote(game) {
            LaunchDecision::Launch
        } else {
            LaunchDecision::GoToGameList
        }
    }
}

/// Replaces every occurrence of `what` by `with`, as `Utils::String::replace` does.
pub(crate) fn replace_all(text: &[u8], what: &[u8], with: &[u8]) -> Vec<u8> {
    let mut out = Vec::with_capacity(text.len());
    text::replace(text, what, with, |piece| out.extend_from_slice(piece));
    out
}

/// Whether `haystack` contains `needle`; an empty needle is always found, like `std::string::find`.
pub(crate) fn contains(haystack: &[u8], needle: &[u8]) -> bool {
    if needle.is_empty() {
        return true;
    }
    text::find(haystack, needle, 0).is_some()
}

#[cfg(test)]
mod basic_tests {
    use super::*;

    type EventLog = Vec<(Vec<u8>, Vec<Vec<u8>>)>;

    struct Fake {
        settings: std::collections::HashMap<Vec<u8>, Vec<u8>>,
        bools: std::collections::HashMap<Vec<u8>, bool>,
        ints: std::collections::HashMap<Vec<u8>, i32>,
        random: Vec<i32>,
        logs: std::cell::RefCell<Vec<(Level, Vec<u8>)>>,
        events: std::cell::RefCell<EventLog>,
        audio: std::cell::RefCell<Vec<&'static str>>,
        power: std::cell::RefCell<Vec<bool>>,
        viewing: Viewing,
        cursor: Option<usize>,
        selected_system: Vec<u8>,
        suspended: std::cell::Cell<bool>,
        suspend_supported: bool,
        power_mode: i32,
    }

    impl Fake {
        fn new() -> Self {
            Self {
                settings: Default::default(),
                bools: Default::default(),
                ints: Default::default(),
                random: vec![0],
                logs: Default::default(),
                events: Default::default(),
                audio: Default::default(),
                power: Default::default(),
                viewing: Viewing::Other,
                cursor: None,
                selected_system: b"nes".to_vec(),
                suspended: std::cell::Cell::new(false),
                suspend_supported: true,
                power_mode: 10_000,
            }
        }
    }

    impl Host for Fake {
        fn setting_string(&self, name: &[u8]) -> Vec<u8> {
            self.settings.get(name).cloned().unwrap_or_default()
        }
        fn setting_bool(&self, name: &[u8]) -> bool {
            *self.bools.get(name).unwrap_or(&false)
        }
        fn setting_int(&self, name: &[u8]) -> i32 {
            *self.ints.get(name).unwrap_or(&0)
        }
        fn system_conf(&self, _: &[u8]) -> Vec<u8> {
            Vec::new()
        }
        fn random(&self, max: i32) -> i32 {
            if max <= 1 {
                0
            } else {
                self.random[0] % max
            }
        }
        fn log(&self, level: Level, text: &[u8]) {
            self.logs.borrow_mut().push((level, text.to_vec()));
        }
        fn now(&self) -> i64 {
            0
        }
        fn format_time(&self, _: i64, _: &[u8]) -> Vec<u8> {
            Vec::new()
        }
        fn language(&self) -> Vec<u8> {
            b"en_US".to_vec()
        }
        fn exists(&self, _: &[u8]) -> bool {
            false
        }
        fn is_directory(&self, _: &[u8]) -> bool {
            false
        }
        fn is_regular_file(&self, _: &[u8]) -> bool {
            false
        }
        fn dir_content(&self, _: &[u8], _: bool) -> Vec<Vec<u8>> {
            Vec::new()
        }
        fn read_text(&self, _: &[u8]) -> Vec<u8> {
            Vec::new()
        }
        fn screenshot_path(&self) -> Vec<u8> {
            Vec::new()
        }
        fn menu_font_path(&self) -> Vec<u8> {
            Vec::new()
        }
        fn letter_height(&self, _: i32, _: &[u8]) -> f32 {
            0.0
        }
        fn systems(&self) -> Vec<SystemInfo> {
            Vec::new()
        }
        fn files_recursive(&self, _: usize) -> Vec<usize> {
            Vec::new()
        }
        fn game_video_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_image_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_marquee_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_path(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_system_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_system_full_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_source_system_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_source_system_full_name(&self, _: usize) -> Vec<u8> {
            Vec::new()
        }
        fn game_is_remote(&self, _: usize) -> bool {
            false
        }
        fn decoration_sets(&self, _: usize) -> Vec<DecorationSet> {
            Vec::new()
        }
        fn fire_event(&self, name: &[u8], args: &[&[u8]]) {
            self.events
                .borrow_mut()
                .push((name.to_vec(), args.iter().map(|arg| arg.to_vec()).collect()));
        }
        fn viewing(&self) -> Viewing {
            self.viewing
        }
        fn game_list_cursor(&self) -> Option<usize> {
            self.cursor
        }
        fn selected_system_name(&self) -> Vec<u8> {
            self.selected_system.clone()
        }
        fn suspend_supported(&self) -> bool {
            self.suspend_supported
        }
        fn suspend(&self) {
            self.suspended.set(true);
        }
        fn power_mode(&self) -> i32 {
            self.power_mode
        }
        fn power_saver_running(&self, running: bool) {
            self.power.borrow_mut().push(running);
        }
        fn audio_deinit(&self) {
            self.audio.borrow_mut().push("deinit");
        }
        fn audio_init(&self) {
            self.audio.borrow_mut().push("init");
        }
        fn audio_change_playlist(&self) {
            self.audio.borrow_mut().push("playlist");
        }
        fn audio_play_random_music(&self) {
            self.audio.borrow_mut().push("random");
        }
    }

    #[test]
    fn timeouts_and_sleep_follow_the_behavior() {
        let mut host = Fake::new();
        host.settings
            .insert(b"ScreenSaverBehavior".to_vec(), b"dim".to_vec());
        let mut saver = ScreenSaver::new();
        assert!(!saver.is_active());
        assert!(saver.allow_sleep());
        assert_eq!(saver.next_update_timeout(&host), 0);

        saver.start(&host);
        assert_eq!(saver.state(), State::Active);
        assert_eq!(saver.render_plan(&host, false).static_color, 0x0000_00A0);
        assert_eq!(
            saver.next_update_timeout(&host),
            STATIC_SCREENSAVER_POLL_INTERVAL
        );
        assert!(saver.allow_sleep());

        host.settings
            .insert(b"ScreenSaverBehavior".to_vec(), b"black".to_vec());
        assert_eq!(saver.render_plan(&host, false).static_color, 0x0000_00FF);
    }

    #[test]
    fn static_saver_starts_and_stops() {
        let mut host = Fake::new();
        host.settings
            .insert(b"ScreenSaverBehavior".to_vec(), b"dim".to_vec());
        host.bools.insert(b"StopMusicOnScreenSaver".to_vec(), true);
        host.bools.insert(b"audio.bgmusic".to_vec(), true);
        host.viewing = Viewing::Other;
        let mut saver = ScreenSaver::new();
        let start = saver.start(&host);
        assert_eq!(start.media, MediaKind::None);
        assert_eq!(saver.state(), State::Active);
        assert_eq!(host.power.borrow().as_slice(), &[false][..]);
        assert_eq!(
            host.audio.borrow().as_slice(),
            &["init", "random", "deinit"][..]
        );

        let stop = saver.stop(&host);
        assert!(!stop.fading_from_image);
        assert_eq!(saver.state(), State::Inactive);
        assert_eq!(host.power.borrow().as_slice(), &[false, false][..]);
        assert_eq!(
            host.audio.borrow().as_slice(),
            &["init", "random", "deinit", "init", "random"][..]
        );
        assert_eq!(
            host.events.borrow().as_slice(),
            &[
                (b"screensaver-start".to_vec(), vec![b"dim".to_vec()]),
                (b"screensaver-stop".to_vec(), vec![]),
            ][..]
        );
    }
}

#[cfg(test)]
mod tests;
