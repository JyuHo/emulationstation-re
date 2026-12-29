//! The screensaver: states, media selection, labels, decorations and render plans.

use crate::text::{append_to_vec, Append, Text, Texts};
use es_utils::screensaver::view::{
    GamePlan, GameSaver, LabelPlan, MediaPlan, RenderPlan as ViewRenderPlan, Screen,
};
use es_utils::screensaver::{
    DecorationSet, Host, LaunchDecision, Level, RenderPlan as SystemRenderPlan, ScreenSaver,
    StartResult, SystemInfo, Viewing,
};
use std::ffi::c_void;

/// `EsSaverAddPath` of `es_rust_screensaver.h`.
type AddPath = unsafe extern "C" fn(*mut c_void, Text);
/// `EsSaverAddGame` of `es_rust_screensaver.h`.
type AddGame = unsafe extern "C" fn(*mut c_void, u64);
/// `EsSaverAddSystem` of `es_rust_screensaver.h`.
type AddSystem = unsafe extern "C" fn(*mut c_void, u64, bool, bool, bool, bool);
/// `EsSaverAddDecoration` of `es_rust_screensaver.h`.
type AddDecoration = unsafe extern "C" fn(*mut c_void, Text, Text, Text);

/// `EsSaverHost` of `es_rust_screensaver.h`.
#[repr(C)]
pub struct SaverHost {
    context: *mut c_void,
    setting_string: Option<unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append)>,
    setting_bool: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    setting_int: Option<unsafe extern "C" fn(*mut c_void, Text) -> i32>,
    system_conf: Option<unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append)>,
    random: Option<unsafe extern "C" fn(*mut c_void, i32) -> i32>,
    log: Option<unsafe extern "C" fn(*mut c_void, Level, Text)>,
    now: Option<unsafe extern "C" fn(*mut c_void) -> i64>,
    format_time: Option<unsafe extern "C" fn(*mut c_void, i64, Text, *mut c_void, Append)>,
    language: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    exists: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    is_directory: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    is_regular_file: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    dir_content: Option<unsafe extern "C" fn(*mut c_void, Text, bool, *mut c_void, AddPath)>,
    read_text: Option<unsafe extern "C" fn(*mut c_void, Text, *mut c_void, Append)>,
    screenshot_path: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    menu_font_path: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    letter_height: Option<unsafe extern "C" fn(*mut c_void, i32, Text) -> f32>,
    systems: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, AddSystem)>,
    files_recursive: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, AddGame)>,
    game_video_path: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_image_path: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_marquee_path: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_path: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_name: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_system_name: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_system_full_name: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_source_system_name: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_source_system_full_name:
        Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    game_is_remote: Option<unsafe extern "C" fn(*mut c_void, u64) -> bool>,
    decoration_sets: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, AddDecoration)>,
    fire_event: Option<unsafe extern "C" fn(*mut c_void, Text, Texts)>,
    viewing: Option<unsafe extern "C" fn(*mut c_void) -> u8>,
    game_list_cursor: Option<unsafe extern "C" fn(*mut c_void) -> u64>,
    selected_system_name: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    suspend_supported: Option<unsafe extern "C" fn(*mut c_void) -> bool>,
    suspend: Option<unsafe extern "C" fn(*mut c_void)>,
    power_mode: Option<unsafe extern "C" fn(*mut c_void) -> i32>,
    power_saver_running: Option<unsafe extern "C" fn(*mut c_void, bool)>,
    audio_deinit: Option<unsafe extern "C" fn(*mut c_void)>,
    audio_init: Option<unsafe extern "C" fn(*mut c_void)>,
    audio_change_playlist: Option<unsafe extern "C" fn(*mut c_void)>,
    audio_play_random_music: Option<unsafe extern "C" fn(*mut c_void)>,
}

struct Callbacks<'a> {
    functions: &'a SaverHost,
}

fn wrote(
    callback: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    context: *mut c_void,
) -> Vec<u8> {
    let mut out = Vec::new();
    if let Some(callback) = callback {
        // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and `append`
        unsafe {
            callback(
                context,
                std::ptr::from_mut(&mut out).cast::<c_void>(),
                append_to_vec,
            )
        };
    }
    out
}

fn wrote_game(
    callback: Option<unsafe extern "C" fn(*mut c_void, u64, *mut c_void, Append)>,
    context: *mut c_void,
    game: usize,
) -> Vec<u8> {
    let mut out = Vec::new();
    if let Some(callback) = callback {
        // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and `append`
        unsafe {
            callback(
                context,
                game as u64,
                std::ptr::from_mut(&mut out).cast::<c_void>(),
                append_to_vec,
            )
        };
    }
    out
}

/// # Safety
/// `out` is a `Vec<Vec<u8>>`, and `path` is valid during the call.
unsafe extern "C" fn add_path(out: *mut c_void, path: Text) {
    // SAFETY: guaranteed by the caller
    let paths = unsafe { &mut *out.cast::<Vec<Vec<u8>>>() };
    // SAFETY: guaranteed by the caller
    paths.push(unsafe { path.get() }.to_vec());
}

/// # Safety
/// `out` is a `Vec<usize>`, and `game` is an address or an identifier.
unsafe extern "C" fn add_game(out: *mut c_void, game: u64) {
    // SAFETY: guaranteed by the caller
    let games = unsafe { &mut *out.cast::<Vec<usize>>() };
    games.push(usize::try_from(game).unwrap_or(0));
}

/// # Safety
/// `out` is a `Vec<SystemInfo>`.
unsafe extern "C" fn add_system(
    out: *mut c_void,
    system: u64,
    is_game_system: bool,
    is_collection: bool,
    has_image_viewer: bool,
    has_ignore: bool,
) {
    // SAFETY: guaranteed by the caller
    let systems = unsafe { &mut *out.cast::<Vec<SystemInfo>>() };
    systems.push(SystemInfo {
        id: usize::try_from(system).unwrap_or(0),
        is_game_system,
        is_collection,
        has_image_viewer_platform: has_image_viewer,
        has_ignore_platform: has_ignore,
    });
}

/// # Safety
/// `out` is a `Vec<DecorationSet>`, and the texts are valid during the call.
unsafe extern "C" fn add_decoration(out: *mut c_void, name: Text, path: Text, image_url: Text) {
    // SAFETY: guaranteed by the caller
    let sets = unsafe { &mut *out.cast::<Vec<DecorationSet>>() };
    // SAFETY: guaranteed by the caller
    let (name, path, image_url) = unsafe { (name.get(), path.get(), image_url.get()) };
    sets.push(DecorationSet {
        name: name.to_vec(),
        path: path.to_vec(),
        image_url: image_url.to_vec(),
    });
}

// SAFETY of the calls: they accept any text, and only use it before they return
impl Host for Callbacks<'_> {
    fn setting_string(&self, name: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        if let Some(callback) = self.functions.setting_string {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and `append`
            unsafe {
                callback(
                    self.functions.context,
                    name.into(),
                    std::ptr::from_mut(&mut out).cast::<c_void>(),
                    append_to_vec,
                )
            };
        }
        out
    }

    fn setting_bool(&self, name: &[u8]) -> bool {
        self.functions.setting_bool.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, name.into()) }
        })
    }

    fn setting_int(&self, name: &[u8]) -> i32 {
        self.functions.setting_int.map_or(0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, name.into()) }
        })
    }

    fn system_conf(&self, name: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        if let Some(callback) = self.functions.system_conf {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and `append`
            unsafe {
                callback(
                    self.functions.context,
                    name.into(),
                    std::ptr::from_mut(&mut out).cast::<c_void>(),
                    append_to_vec,
                )
            };
        }
        out
    }

    fn random(&self, max: i32) -> i32 {
        self.functions.random.map_or(0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, max) }
        })
    }

    fn log(&self, level: Level, text: &[u8]) {
        if let Some(callback) = self.functions.log {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, level, text.into()) };
        }
    }

    fn now(&self) -> i64 {
        self.functions.now.map_or(0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) }
        })
    }

    fn format_time(&self, timestamp: i64, format: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        if let Some(callback) = self.functions.format_time {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and `append`
            unsafe {
                callback(
                    self.functions.context,
                    timestamp,
                    format.into(),
                    std::ptr::from_mut(&mut out).cast::<c_void>(),
                    append_to_vec,
                )
            };
        }
        out
    }

    fn language(&self) -> Vec<u8> {
        wrote(self.functions.language, self.functions.context)
    }

    fn exists(&self, path: &[u8]) -> bool {
        self.functions.exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, path.into()) }
        })
    }

    fn is_directory(&self, path: &[u8]) -> bool {
        self.functions.is_directory.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, path.into()) }
        })
    }

    fn is_regular_file(&self, path: &[u8]) -> bool {
        self.functions.is_regular_file.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, path.into()) }
        })
    }

    fn dir_content(&self, dir: &[u8], recursive: bool) -> Vec<Vec<u8>> {
        let mut content = Vec::new();
        if let Some(callback) = self.functions.dir_content {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and the add function
            unsafe {
                callback(
                    self.functions.context,
                    dir.into(),
                    recursive,
                    std::ptr::from_mut(&mut content).cast::<c_void>(),
                    add_path,
                )
            };
        }
        content
    }

    fn read_text(&self, path: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        if let Some(callback) = self.functions.read_text {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and `append`
            unsafe {
                callback(
                    self.functions.context,
                    path.into(),
                    std::ptr::from_mut(&mut out).cast::<c_void>(),
                    append_to_vec,
                )
            };
        }
        out
    }

    fn screenshot_path(&self) -> Vec<u8> {
        wrote(self.functions.screenshot_path, self.functions.context)
    }

    fn menu_font_path(&self) -> Vec<u8> {
        wrote(self.functions.menu_font_path, self.functions.context)
    }

    fn letter_height(&self, size: i32, font_path: &[u8]) -> f32 {
        self.functions.letter_height.map_or(0.0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, size, font_path.into()) }
        })
    }

    fn systems(&self) -> Vec<SystemInfo> {
        let mut systems = Vec::new();
        if let Some(callback) = self.functions.systems {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and the add function
            unsafe {
                callback(
                    self.functions.context,
                    std::ptr::from_mut(&mut systems).cast::<c_void>(),
                    add_system,
                )
            };
        }
        systems
    }

    fn files_recursive(&self, system: usize) -> Vec<usize> {
        let mut games = Vec::new();
        if let Some(callback) = self.functions.files_recursive {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and the add function
            unsafe {
                callback(
                    self.functions.context,
                    system as u64,
                    std::ptr::from_mut(&mut games).cast::<c_void>(),
                    add_game,
                )
            };
        }
        games
    }

    fn game_video_path(&self, game: usize) -> Vec<u8> {
        wrote_game(self.functions.game_video_path, self.functions.context, game)
    }

    fn game_image_path(&self, game: usize) -> Vec<u8> {
        wrote_game(self.functions.game_image_path, self.functions.context, game)
    }

    fn game_marquee_path(&self, game: usize) -> Vec<u8> {
        wrote_game(
            self.functions.game_marquee_path,
            self.functions.context,
            game,
        )
    }

    fn game_path(&self, game: usize) -> Vec<u8> {
        wrote_game(self.functions.game_path, self.functions.context, game)
    }

    fn game_name(&self, game: usize) -> Vec<u8> {
        wrote_game(self.functions.game_name, self.functions.context, game)
    }

    fn game_system_name(&self, game: usize) -> Vec<u8> {
        wrote_game(
            self.functions.game_system_name,
            self.functions.context,
            game,
        )
    }

    fn game_system_full_name(&self, game: usize) -> Vec<u8> {
        wrote_game(
            self.functions.game_system_full_name,
            self.functions.context,
            game,
        )
    }

    fn game_source_system_name(&self, game: usize) -> Vec<u8> {
        wrote_game(
            self.functions.game_source_system_name,
            self.functions.context,
            game,
        )
    }

    fn game_source_system_full_name(&self, game: usize) -> Vec<u8> {
        wrote_game(
            self.functions.game_source_system_full_name,
            self.functions.context,
            game,
        )
    }

    fn game_is_remote(&self, game: usize) -> bool {
        self.functions.game_is_remote.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, game as u64) }
        })
    }

    fn decoration_sets(&self, game: usize) -> Vec<DecorationSet> {
        let mut sets = Vec::new();
        if let Some(callback) = self.functions.decoration_sets {
            // SAFETY: the caller of the FFI function guarantees that the callback accepts `out` and the add function
            unsafe {
                callback(
                    self.functions.context,
                    game as u64,
                    std::ptr::from_mut(&mut sets).cast::<c_void>(),
                    add_decoration,
                )
            };
        }
        sets
    }

    fn fire_event(&self, name: &[u8], args: &[&[u8]]) {
        if let Some(callback) = self.functions.fire_event {
            let texts: Vec<Text> = args.iter().map(|arg| Text::from(*arg)).collect();
            let list = Texts::from(texts.as_slice());
            // SAFETY: guaranteed by the caller of the FFI function; the texts live during the call
            unsafe { callback(self.functions.context, name.into(), list) };
        }
    }

    fn viewing(&self) -> Viewing {
        let value = self.functions.viewing.map_or(0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) }
        });
        match value {
            1 => Viewing::GameList,
            2 => Viewing::SystemSelect,
            _ => Viewing::Other,
        }
    }

    fn game_list_cursor(&self) -> Option<usize> {
        let value = self.functions.game_list_cursor.map_or(0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) }
        });
        usize::try_from(value).ok().filter(|value| *value != 0)
    }

    fn selected_system_name(&self) -> Vec<u8> {
        wrote(self.functions.selected_system_name, self.functions.context)
    }

    fn suspend_supported(&self) -> bool {
        self.functions.suspend_supported.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) }
        })
    }

    fn suspend(&self) {
        if let Some(callback) = self.functions.suspend {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) };
        }
    }

    fn power_mode(&self) -> i32 {
        self.functions.power_mode.map_or(0, |callback| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) }
        })
    }

    fn power_saver_running(&self, running: bool) {
        if let Some(callback) = self.functions.power_saver_running {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context, running) };
        }
    }

    fn audio_deinit(&self) {
        if let Some(callback) = self.functions.audio_deinit {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) };
        }
    }

    fn audio_init(&self) {
        if let Some(callback) = self.functions.audio_init {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) };
        }
    }

    fn audio_change_playlist(&self) {
        if let Some(callback) = self.functions.audio_change_playlist {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) };
        }
    }

    fn audio_play_random_music(&self) {
        if let Some(callback) = self.functions.audio_play_random_music {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { callback(self.functions.context) };
        }
    }
}

/// `EsSaverLabelPlan` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct FfiLabelPlan {
    present: bool,
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    font_size: i32,
    color: u32,
    glow_color: u32,
    glow_size: u32,
    use_font_object: bool,
    horizontal: u8,
}

impl From<LabelPlan> for FfiLabelPlan {
    fn from(plan: LabelPlan) -> Self {
        Self {
            present: plan.present,
            x: plan.x,
            y: plan.y,
            width: plan.width,
            height: plan.height,
            font_size: plan.font_size,
            color: plan.color,
            glow_color: plan.glow_color,
            glow_size: plan.glow_size,
            use_font_object: plan.use_font_object,
            horizontal: plan.horizontal,
        }
    }
}

/// `EsSaverGamePlan` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct FfiGamePlan {
    viewport_x: i32,
    viewport_y: i32,
    viewport_width: i32,
    viewport_height: i32,
    date: FfiLabelPlan,
    time: FfiLabelPlan,
    game_label: FfiLabelPlan,
    system_label: FfiLabelPlan,
    has_decoration: bool,
    decoration_x: f32,
    decoration_y: f32,
    decoration_max_width: f32,
    decoration_max_height: f32,
    has_marquee: bool,
    marquee_x: f32,
    marquee_y: f32,
    marquee_max_width: f32,
    marquee_max_height: f32,
}

impl From<&GamePlan> for FfiGamePlan {
    fn from(plan: &GamePlan) -> Self {
        Self {
            viewport_x: plan.viewport.x,
            viewport_y: plan.viewport.y,
            viewport_width: plan.viewport.width,
            viewport_height: plan.viewport.height,
            date: plan.date.into(),
            time: plan.time.into(),
            game_label: plan.game_label.into(),
            system_label: plan.system_label.into(),
            has_decoration: plan.has_decoration,
            decoration_x: plan.decoration_x,
            decoration_y: plan.decoration_y,
            decoration_max_width: plan.decoration_max_width,
            decoration_max_height: plan.decoration_max_height,
            has_marquee: plan.has_marquee,
            marquee_x: plan.marquee_x,
            marquee_y: plan.marquee_y,
            marquee_max_width: plan.marquee_max_width,
            marquee_max_height: plan.marquee_max_height,
        }
    }
}

/// `EsSaverScreen` of `es_rust_screensaver.h`.
#[repr(C)]
pub struct SaverScreen {
    width: i32,
    height: i32,
    proportion: f32,
    is_vertical: bool,
}

impl From<SaverScreen> for Screen {
    fn from(screen: SaverScreen) -> Self {
        Self {
            width: screen.width,
            height: screen.height,
            proportion: screen.proportion,
            is_vertical: screen.is_vertical,
        }
    }
}

/// `EsSaverMediaPlan` of `es_rust_screensaver.h`.
#[repr(C)]
pub struct SaverMediaPlan {
    x: f32,
    y: f32,
    width: f32,
    height: f32,
    stretch: bool,
}

impl From<MediaPlan> for SaverMediaPlan {
    fn from(plan: MediaPlan) -> Self {
        Self {
            x: plan.x,
            y: plan.y,
            width: plan.width,
            height: plan.height,
            stretch: plan.stretch,
        }
    }
}

/// `EsSaverRender` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Default)]
pub struct SaverRender {
    kind: u8,
    draw_video: bool,
    video_opacity: u8,
    draw_fading_image: bool,
    draw_image: bool,
    image_rect_color: u32,
    image_opacity: u8,
    static_color: u32,
}

impl From<SystemRenderPlan> for SaverRender {
    fn from(plan: SystemRenderPlan) -> Self {
        Self {
            kind: plan.kind as u8,
            draw_video: plan.draw_video,
            video_opacity: plan.video_opacity,
            draw_fading_image: plan.draw_fading_image,
            draw_image: plan.draw_image,
            image_rect_color: plan.image_rect_color,
            image_opacity: plan.image_opacity,
            static_color: plan.static_color,
        }
    }
}

/// `EsSaverGameRender` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Default)]
pub struct GameRender {
    viewport_x: i32,
    viewport_y: i32,
    viewport_width: i32,
    viewport_height: i32,
    show_marquee: bool,
    marquee_opacity: u8,
    show_game_label: bool,
    game_label_opacity: u8,
    show_system_label: bool,
    system_label_opacity: u8,
    show_decoration: bool,
    decoration_opacity: u8,
    show_date: bool,
    date_opacity: u8,
    show_time: bool,
    time_opacity: u8,
    debug_rect: bool,
    debug_color: u32,
}

impl From<ViewRenderPlan> for GameRender {
    fn from(plan: ViewRenderPlan) -> Self {
        Self {
            viewport_x: plan.viewport.x,
            viewport_y: plan.viewport.y,
            viewport_width: plan.viewport.width,
            viewport_height: plan.viewport.height,
            show_marquee: plan.show_marquee,
            marquee_opacity: plan.marquee_opacity,
            show_game_label: plan.show_game_label,
            game_label_opacity: plan.game_label_opacity,
            show_system_label: plan.show_system_label,
            system_label_opacity: plan.system_label_opacity,
            show_decoration: plan.show_decoration,
            decoration_opacity: plan.decoration_opacity,
            show_date: plan.show_date,
            date_opacity: plan.date_opacity,
            show_time: plan.show_time,
            time_opacity: plan.time_opacity,
            debug_rect: plan.debug_rect,
            debug_color: plan.debug_color,
        }
    }
}

/// `EsSaverStart` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct SaverStart {
    cancel_screen_saver: bool,
    fading_from_image: bool,
    media: u8,
}

impl From<&StartResult> for SaverStart {
    fn from(result: &StartResult) -> Self {
        Self {
            cancel_screen_saver: result.cancel_screen_saver,
            fading_from_image: result.fading_from_image,
            media: result.media as u8,
        }
    }
}

/// `EsSaverStop` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct SaverStop {
    fading_from_image: bool,
}

/// `EsSaverUpdate` of `es_rust_screensaver.h`.
#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct SaverUpdate {
    has_start: bool,
    clear_fading: bool,
    start: SaverStart,
}

fn give(bytes: &[u8], out: *mut c_void, append: Append) {
    if !bytes.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append(out, bytes.as_ptr(), bytes.len()) };
    }
}

#[no_mangle]
pub extern "C" fn es_saver_new() -> *mut ScreenSaver {
    Box::into_raw(Box::new(ScreenSaver::new()))
}

/// # Safety
/// `state` comes from `es_saver_new` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_saver_free(state: *mut ScreenSaver) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

/// # Safety
/// `state` and `host` are valid, and the functions of `host` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_saver_reset_counts(state: &mut ScreenSaver) {
    state.reset_counts();
}

/// # Safety
/// `state` and `host` are valid, and the functions of `host` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_saver_count_game_list_nodes(
    state: &mut ScreenSaver,
    host: &SaverHost,
    video: bool,
) -> u64 {
    let callbacks = Callbacks { functions: host };
    state.count_game_list_nodes(&callbacks, video) as u64
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `append` accepts `path_out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_start(
    state: &mut ScreenSaver,
    host: &SaverHost,
    out: &mut SaverStart,
    path_out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { functions: host };
    let result = state.start(&callbacks);
    *out = SaverStart::from(&result);
    give(&result.path, path_out, append);
}

/// # Safety
/// `state`, `host` and `out` are valid, and the functions of `host` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_saver_stop(
    state: &mut ScreenSaver,
    host: &SaverHost,
    out: &mut SaverStop,
) {
    let callbacks = Callbacks { functions: host };
    let result = state.stop(&callbacks);
    *out = SaverStop {
        fading_from_image: result.fading_from_image,
    };
}

/// # Safety
/// `state`, `host` and `out` are valid, the functions of `host` accept its context, and `append` accepts `path_out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_next_video(
    state: &mut ScreenSaver,
    host: &SaverHost,
    out: &mut SaverStart,
    path_out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { functions: host };
    let result = state.next_video(&callbacks);
    *out = SaverStart::from(&result);
    give(&result.path, path_out, append);
}

/// # Safety
/// `state`, `host` and `out` are valid, the functions of `host` accept its context, and `append` accepts `path_out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_update(
    state: &mut ScreenSaver,
    delta: i32,
    host: &SaverHost,
    out: &mut SaverUpdate,
    path_out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { functions: host };
    let update = state.update(delta, &callbacks);
    let start = update.start.as_ref().map(SaverStart::from);
    *out = SaverUpdate {
        has_start: start.is_some(),
        clear_fading: update.clear_fading,
        start: start.unwrap_or_default(),
    };
    if let Some(result) = &update.start {
        give(&result.path, path_out, append);
    }
}

/// # Safety
/// `state` and `host` are valid, and the functions of `host` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_saver_next_update_timeout(
    state: &ScreenSaver,
    host: &SaverHost,
) -> i32 {
    let callbacks = Callbacks { functions: host };
    state.next_update_timeout(&callbacks)
}

#[no_mangle]
pub extern "C" fn es_saver_allow_sleep(state: &ScreenSaver) -> bool {
    state.allow_sleep()
}

#[no_mangle]
pub extern "C" fn es_saver_is_active(state: &ScreenSaver) -> bool {
    state.is_active()
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_saver_render(
    state: &ScreenSaver,
    host: &SaverHost,
    image_has_image: bool,
    out: &mut SaverRender,
) {
    let callbacks = Callbacks { functions: host };
    *out = state.render_plan(&callbacks, image_has_image).into();
}

#[no_mangle]
pub extern "C" fn es_saver_current_game(state: &ScreenSaver) -> u64 {
    state.current_game().map_or(0, |game| game as u64)
}

/// # Safety
/// `state` and `host` are valid, and the functions of `host` accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_saver_launch_decision(state: &ScreenSaver, host: &SaverHost) -> u8 {
    let callbacks = Callbacks { functions: host };
    let decision: LaunchDecision = state.launch_decision(&callbacks);
    decision as u8
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_pick_random_game_media(
    state: &mut ScreenSaver,
    host: &SaverHost,
    video: bool,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { functions: host };
    let path = state.pick_random_game_media(&callbacks, video);
    give(&path, out, append);
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_pick_random_custom_image(
    state: &mut ScreenSaver,
    host: &SaverHost,
    video: bool,
    out: *mut c_void,
    append: Append,
) {
    let callbacks = Callbacks { functions: host };
    let path = state.pick_random_custom_image(&callbacks, video);
    give(&path, out, append);
}

#[no_mangle]
pub extern "C" fn es_saver_state(state: &ScreenSaver) -> u8 {
    state.state() as u8
}

#[no_mangle]
pub extern "C" fn es_saver_opacity(state: &ScreenSaver) -> f32 {
    state.opacity()
}

#[no_mangle]
pub extern "C" fn es_saver_timer(state: &ScreenSaver) -> i32 {
    state.timer()
}

#[no_mangle]
pub extern "C" fn es_saver_video_change_time(state: &ScreenSaver) -> i32 {
    state.video_change_time()
}

#[no_mangle]
pub extern "C" fn es_saver_loading_next(state: &ScreenSaver) -> bool {
    state.loading_next()
}

#[no_mangle]
pub extern "C" fn es_saver_has_video(state: &ScreenSaver) -> bool {
    state.has_video()
}

#[no_mangle]
pub extern "C" fn es_saver_has_image(state: &ScreenSaver) -> bool {
    state.has_image()
}

#[no_mangle]
pub extern "C" fn es_saver_has_fading_image(state: &ScreenSaver) -> bool {
    state.has_fading_image()
}

#[no_mangle]
pub extern "C" fn es_saver_media_count(state: &ScreenSaver, video: bool) -> u64 {
    state.media_count(video) as u64
}

#[no_mangle]
pub extern "C" fn es_saver_media_loaded(state: &ScreenSaver, video: bool) -> bool {
    state.media_loaded(video)
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_game_name(state: &ScreenSaver, out: *mut c_void, append: Append) {
    give(state.game_name(), out, append);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_saver_system_name(
    state: &ScreenSaver,
    out: *mut c_void,
    append: Append,
) {
    give(state.system_name(), out, append);
}

/// # Safety
/// `host` is valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_new(
    host: &SaverHost,
    screen: SaverScreen,
    out: &mut FfiGamePlan,
) -> *mut GameSaver {
    let callbacks = Callbacks { functions: host };
    let saver = GameSaver::new(&callbacks, screen.into());
    *out = FfiGamePlan::from(&saver.plan());
    Box::into_raw(Box::new(saver))
}

/// # Safety
/// `state` comes from `es_game_saver_new` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_free(state: *mut GameSaver) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_game_saver_set_opacity(state: &mut GameSaver, opacity: u8) {
    state.set_opacity(opacity);
}

#[no_mangle]
pub extern "C" fn es_game_saver_opacity(state: &GameSaver) -> u8 {
    state.opacity()
}

#[no_mangle]
pub extern "C" fn es_game_saver_plan(state: &GameSaver, out: &mut FfiGamePlan) {
    *out = FfiGamePlan::from(&state.plan());
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_set_game(
    state: &mut GameSaver,
    host: &SaverHost,
    game: u64,
    screen: SaverScreen,
    out: &mut FfiGamePlan,
) {
    let callbacks = Callbacks { functions: host };
    let game = usize::try_from(game).ok().filter(|game| *game != 0);
    state.set_game(&callbacks, game, screen.into());
    *out = FfiGamePlan::from(&state.plan());
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and the append functions accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_update(
    state: &mut GameSaver,
    delta: i32,
    host: &SaverHost,
    date_out: *mut c_void,
    append_date: Append,
    time_out: *mut c_void,
    append_time: Append,
) -> bool {
    let callbacks = Callbacks { functions: host };
    let update = state.update(delta, &callbacks);
    if update.changed {
        give(&update.date, date_out, append_date);
        give(&update.time, time_out, append_time);
    }
    update.changed
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and the append functions accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_video_update(
    state: &mut GameSaver,
    delta: i32,
    has_video: bool,
    host: &SaverHost,
    date_out: *mut c_void,
    append_date: Append,
    time_out: *mut c_void,
    append_time: Append,
) -> bool {
    let callbacks = Callbacks { functions: host };
    let update = state.video_update(delta, has_video, &callbacks);
    if update.changed {
        give(&update.date, date_out, append_date);
        give(&update.time, time_out, append_time);
    }
    update.changed
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_image_set(
    state: &mut GameSaver,
    host: &SaverHost,
    out: &mut SaverMediaPlan,
) {
    let callbacks = Callbacks { functions: host };
    *out = state.image_set(&callbacks).into();
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_video_set(
    state: &mut GameSaver,
    host: &SaverHost,
    out: &mut SaverMediaPlan,
) {
    let callbacks = Callbacks { functions: host };
    *out = state.video_set(&callbacks).into();
}

#[no_mangle]
pub extern "C" fn es_game_saver_video_fade(state: &GameSaver) -> f32 {
    state.video_fade()
}

#[no_mangle]
pub extern "C" fn es_game_saver_video_time(state: &GameSaver) -> i32 {
    state.video_time()
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_render(
    state: &GameSaver,
    host: &SaverHost,
    out: &mut GameRender,
) {
    let callbacks = Callbacks { functions: host };
    *out = state.render(&callbacks).into();
}

/// # Safety
/// `state` and `host` are valid, the functions of `host` accept its context, and `out` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_video_render(
    state: &GameSaver,
    host: &SaverHost,
    out: &mut GameRender,
) {
    let callbacks = Callbacks { functions: host };
    *out = state.video_render(&callbacks).into();
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_font_path(
    state: &GameSaver,
    out: *mut c_void,
    append: Append,
) {
    give(state.font_path(), out, append);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_decoration_path(
    state: &GameSaver,
    out: *mut c_void,
    append: Append,
) {
    give(state.decoration_path(), out, append);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_marquee_path(
    state: &GameSaver,
    out: *mut c_void,
    append: Append,
) {
    give(state.marquee_path(), out, append);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_game_text(
    state: &GameSaver,
    out: *mut c_void,
    append: Append,
) {
    give(state.game_text(), out, append);
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_saver_system_text(
    state: &GameSaver,
    out: *mut c_void,
    append: Append,
) {
    give(state.system_text(), out, append);
}
