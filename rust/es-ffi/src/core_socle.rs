//! The C interface of the base of es-core: the log, the watchers, the resources, the renderer and
//! ImageIO. The rules and the state are in the `core_*` modules of `es-utils`.

use crate::bytes;
use crate::text::{sink, Append, Text};
use es_utils::core_image::{self, PngPlan};
use es_utils::core_log::{self, Batch, LogState, RotationPlan};
use es_utils::core_renderers::{self, FrameState, GlVersion, WindowMode};
use es_utils::core_resources::{self, ThemeFontInput};
use es_utils::core_watchers::{battery_changed, Battery, Host as WatcherHost, Network, Watchers};
use es_utils::pictures::Limit;
use std::ffi::c_void;

/// # Safety
/// `text` points to its bytes.
unsafe fn text_bytes<'a>(text: Text) -> &'a [u8] {
    // SAFETY: guaranteed by the caller
    unsafe { text.get() }
}

// ---------------------------------------------------------------------------------------------
// Log

#[repr(C)]
pub struct LogDateTime {
    year: i32,
    month: i32,
    day: i32,
    hour: i32,
    minute: i32,
    second: i32,
}

/// # Safety
/// `setting` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_level(debug: bool, setting: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    core_log::configured_level(debug, unsafe { text_bytes(setting) })
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_prefix(
    time: LogDateTime,
    thread_id: u64,
    level: i32,
    out: *mut c_void,
    append: Append,
) {
    let time = core_log::DateTime {
        year: time.year,
        month: time.month,
        day: time.day,
        hour: time.hour,
        minute: time.minute,
        second: time.second,
    };
    let prefix = core_log::format_prefix(time, thread_id, level);
    // SAFETY: guaranteed by the caller; `append` copies the text
    unsafe { sink(out, append)(&prefix) };
}

/// # Safety
/// `folder` is valid during the call. The result is freed with `es_core_log_rotation_free`.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_rotation_new(
    folder: Text,
    max_archives: usize,
) -> *mut RotationPlan {
    // SAFETY: guaranteed by the caller
    let folder = unsafe { text_bytes(folder) };
    Box::into_raw(Box::new(RotationPlan::new(folder, max_archives)))
}

/// # Safety
/// `plan` comes from `es_core_log_rotation_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_rotation_free(plan: *mut RotationPlan) {
    if !plan.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(plan) });
    }
}

/// # Safety
/// `plan` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_rotation_log_path(
    plan: &RotationPlan,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&plan.log_path) };
}

/// # Safety
/// `plan` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_rotation_remove_path(
    plan: &RotationPlan,
    out: *mut c_void,
    append: Append,
) {
    if let Some(path) = &plan.remove_path {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(path) };
    }
}

#[no_mangle]
pub extern "C" fn es_core_log_rotation_rename_count(plan: &RotationPlan) -> usize {
    plan.renames.len()
}

/// # Safety
/// `plan` is valid; both `append` callbacks accept their `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_core_log_rotation_rename(
    plan: &RotationPlan,
    index: usize,
    from_out: *mut c_void,
    append_from: Append,
    to_out: *mut c_void,
    append_to: Append,
) -> bool {
    let Some((from, to)) = plan.renames.get(index) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe {
        sink(from_out, append_from)(from);
        sink(to_out, append_to)(to);
    }
    true
}

/// # Safety
/// `message` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_elapsed(
    message: Text,
    elapsed_ms: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let text = core_log::elapsed_message(unsafe { text_bytes(message) }, elapsed_ms);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) };
}

#[no_mangle]
pub extern "C" fn es_core_log_state_new() -> *mut LogState {
    Box::into_raw(Box::new(LogState::new()))
}

/// # Safety
/// `state` comes from `es_core_log_state_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_state_free(state: *mut LogState) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_core_log_state_open(state: &LogState, level: i32, debug_to_stderr: bool) {
    state.open(level, debug_to_stderr);
}

#[no_mangle]
pub extern "C" fn es_core_log_state_disable(state: &LogState) -> bool {
    state.disable()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_is_enabled(state: &LogState) -> bool {
    state.is_enabled()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_set_level(state: &LogState, level: i32) {
    state.set_level(level);
}

#[no_mangle]
pub extern "C" fn es_core_log_state_level(state: &LogState) -> i32 {
    state.level()
}

/// # Safety
/// `data` points to `length` readable bytes.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_state_enqueue(
    state: &LogState,
    level: i32,
    data: *const u8,
    length: usize,
) {
    // SAFETY: guaranteed by the caller
    state.enqueue(level, unsafe { bytes(data, length) }.to_vec());
}

#[no_mangle]
pub extern "C" fn es_core_log_state_set_shutdown(state: &LogState, value: bool) {
    state.set_shutdown(value);
}

#[no_mangle]
pub extern "C" fn es_core_log_state_is_shutdown(state: &LogState) -> bool {
    state.is_shutdown()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_needs_work(state: &LogState) -> bool {
    state.needs_work()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_set_emergency(state: &LogState, value: bool) {
    state.set_emergency(value);
}

#[no_mangle]
pub extern "C" fn es_core_log_state_emergency(state: &LogState) -> bool {
    state.emergency()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_take_emergency(state: &LogState) -> bool {
    state.take_emergency()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_count_batch(state: &LogState) -> bool {
    state.count_batch()
}

#[no_mangle]
pub extern "C" fn es_core_log_state_take_batch(state: &LogState) -> *mut Batch {
    Box::into_raw(Box::new(state.take_batch()))
}

#[no_mangle]
pub extern "C" fn es_core_log_batch_count(batch: &Batch) -> usize {
    batch.len()
}

/// # Safety
/// `length` and `to_stderr` are valid, and the returned pointer is used while `batch` is alive.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_batch_line(
    batch: &Batch,
    index: usize,
    length: *mut usize,
    to_stderr: *mut bool,
) -> *const u8 {
    let Some((line, mirror)) = batch.line(index) else {
        return std::ptr::null();
    };
    // SAFETY: guaranteed by the caller
    unsafe {
        *length = line.len();
        *to_stderr = mirror;
    }
    line.as_ptr()
}

/// # Safety
/// `batch` comes from `es_core_log_state_take_batch`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_log_batch_free(batch: *mut Batch) {
    if !batch.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(batch) });
    }
}

// ---------------------------------------------------------------------------------------------
// Watchers

/// # Safety
/// `previous` and `next` are valid.
#[no_mangle]
pub extern "C" fn es_core_battery_changed(previous: &Battery, next: &Battery) -> bool {
    battery_changed(*previous, *next)
}

/// # Safety
/// The result is freed with `es_core_network_watcher_free`.
#[no_mangle]
pub extern "C" fn es_core_network_watcher_new(plane_mode_supported: bool) -> *mut Network {
    Box::into_raw(Box::new(Network::with_plane_mode_supported(
        plane_mode_supported,
    )))
}

/// # Safety
/// `state` comes from `es_core_network_watcher_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_network_watcher_free(state: *mut Network) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[repr(C)]
pub struct NetworkStateData {
    is_connected: bool,
    is_plane_mode: bool,
}

/// # Safety
/// `state`, `ip` and `out` are valid; `state` is not used by another thread.
#[no_mangle]
pub unsafe extern "C" fn es_core_network_watcher_update(
    state: *mut Network,
    ip: Text,
    plane_mode_enabled: bool,
    out: &mut NetworkStateData,
) -> bool {
    // SAFETY: guaranteed by the caller
    let network = unsafe { &mut *state };
    // SAFETY: guaranteed by the caller
    let ip = unsafe { text_bytes(ip) };
    let changed = network.update_plane_mode(ip, plane_mode_enabled);
    out.is_connected = network.is_connected();
    out.is_plane_mode = network.is_plane_mode();
    changed
}

#[repr(C)]
pub struct WatchersHost {
    context: *mut c_void,
    is_running: unsafe extern "C" fn(*mut c_void) -> bool,
    enabled: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    update_time: unsafe extern "C" fn(*mut c_void, *mut c_void) -> i32,
    check: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    changed: unsafe extern "C" fn(*mut c_void, *mut c_void),
}

struct HostAdapter<'a> {
    host: &'a WatchersHost,
}

impl WatcherHost for HostAdapter<'_> {
    fn is_running(&self) -> bool {
        // SAFETY: the functions and their context are valid during the round
        unsafe { (self.host.is_running)(self.host.context) }
    }

    fn enabled(&self, component: usize) -> bool {
        // SAFETY: as above; the component pointer is valid during the round
        unsafe { (self.host.enabled)(self.host.context, component as *mut c_void) }
    }

    fn update_time(&self, component: usize) -> i32 {
        // SAFETY: as above
        unsafe { (self.host.update_time)(self.host.context, component as *mut c_void) }
    }

    fn check(&self, component: usize) -> bool {
        // SAFETY: as above
        unsafe { (self.host.check)(self.host.context, component as *mut c_void) }
    }

    fn changed(&self, component: usize) {
        // SAFETY: as above
        unsafe { (self.host.changed)(self.host.context, component as *mut c_void) }
    }
}

#[no_mangle]
pub extern "C" fn es_core_watchers_new() -> *mut Watchers {
    Box::into_raw(Box::new(Watchers::new()))
}

/// # Safety
/// `state` comes from `es_core_watchers_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_core_watchers_free(state: *mut Watchers) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

#[no_mangle]
pub extern "C" fn es_core_watchers_register(
    state: &Watchers,
    component: *mut c_void,
    now_ns: i64,
    initial_ms: i32,
) {
    state.register(component as usize, now_ns, initial_ms);
}

#[no_mangle]
pub extern "C" fn es_core_watchers_reset(state: &Watchers, component: *mut c_void, now_ns: i64) {
    state.reset(component as usize, now_ns);
}

#[no_mangle]
pub extern "C" fn es_core_watchers_component_count(state: &Watchers) -> usize {
    state.component_count()
}

#[no_mangle]
pub extern "C" fn es_core_watchers_component_at(state: &Watchers, index: usize) -> *mut c_void {
    state
        .component_at(index)
        .map_or(std::ptr::null_mut(), |ptr| ptr as *mut c_void)
}

#[no_mangle]
pub extern "C" fn es_core_watchers_clear_components(state: &Watchers) {
    state.clear_components();
}

#[no_mangle]
pub extern "C" fn es_core_watchers_add_notification(state: &Watchers, listener: *mut c_void) {
    state.add_notification(listener as usize);
}

#[no_mangle]
pub extern "C" fn es_core_watchers_remove_notification(state: &Watchers, listener: *mut c_void) {
    state.remove_notification(listener as usize);
}

#[no_mangle]
pub extern "C" fn es_core_watchers_notification_count(state: &Watchers) -> usize {
    state.notification_count()
}

#[no_mangle]
pub extern "C" fn es_core_watchers_notification_at(state: &Watchers, index: usize) -> *mut c_void {
    state
        .notification_at(index)
        .map_or(std::ptr::null_mut(), |ptr| ptr as *mut c_void)
}

#[no_mangle]
pub extern "C" fn es_core_watchers_set_running(state: &Watchers, value: bool) {
    state.set_running(value);
}

#[no_mangle]
pub extern "C" fn es_core_watchers_is_running(state: &Watchers) -> bool {
    state.is_running()
}

#[no_mangle]
pub extern "C" fn es_core_watchers_set_paused(state: &Watchers, value: bool) {
    state.set_paused(value);
}

#[no_mangle]
pub extern "C" fn es_core_watchers_is_paused(state: &Watchers) -> bool {
    state.is_paused()
}

/// # Safety
/// `host` and its function pointers stay valid during the round.
#[no_mangle]
pub unsafe extern "C" fn es_core_watchers_run_round(
    state: &Watchers,
    host: &WatchersHost,
    now_ns: i64,
) {
    state.run_round(&HostAdapter { host }, now_ns);
}

// ---------------------------------------------------------------------------------------------
// Resources

#[repr(C)]
pub struct FontChoiceData {
    size: i32,
    drawn: i32,
}

/// # Safety
/// `path`, `default_path` are valid and `append_path` accepts `out_path`.
#[no_mangle]
pub unsafe extern "C" fn es_core_font_choice(
    requested: i32,
    scale: f32,
    path: Text,
    default_path: Text,
    out: &mut FontChoiceData,
    out_path: *mut c_void,
    append_path: Append,
) {
    // SAFETY: guaranteed by the caller
    let (path, default_path) = unsafe { (text_bytes(path), text_bytes(default_path)) };
    let choice = core_resources::font_choice(requested, scale, path, default_path);
    out.size = choice.size;
    out.drawn = choice.drawn;
    // SAFETY: guaranteed by the caller
    unsafe { sink(out_path, append_path)(&choice.path) };
}

/// # Safety
/// All texts are valid and `append_path` accepts `out_path`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_core_theme_font(
    has_original: bool,
    original_size: i32,
    original_path: Text,
    properties: u32,
    has_font_size: bool,
    font_size: f32,
    has_font_path: bool,
    font_path: Text,
    default_path: Text,
    screen_width: i32,
    screen_height: i32,
    out_size: *mut i32,
    out_path: *mut c_void,
    append_path: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let original_path = unsafe { text_bytes(original_path) };
    let original = has_original.then_some((original_size, original_path));
    let font_path = if has_font_path {
        // SAFETY: guaranteed by the caller
        Some(unsafe { text_bytes(font_path) })
    } else {
        None
    };
    // SAFETY: guaranteed by the caller
    let default_path = unsafe { text_bytes(default_path) };
    let input = ThemeFontInput {
        original,
        has_size_property: properties & core_resources::THEME_FONT_SIZE != 0,
        has_path_property: properties & core_resources::THEME_FONT_PATH != 0,
        font_size: has_font_size.then_some(font_size),
        font_path,
        screen_width,
        screen_height,
        default_path,
    };
    let Some(font) = core_resources::theme_font(&input) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe {
        *out_size = font.size;
        sink(out_path, append_path)(&font.path);
    }
    true
}

#[repr(C)]
pub struct TextureOptionsData {
    is_kept: bool,
    is_read_later: bool,
}

/// # Safety
/// `path` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_texture_options(
    dynamic: bool,
    path: Text,
    force_load: bool,
    async_images: bool,
) -> TextureOptionsData {
    // SAFETY: guaranteed by the caller
    let path = unsafe { text_bytes(path) };
    let options = core_resources::texture_options(dynamic, path, force_load, async_images);
    TextureOptionsData {
        is_kept: options.is_kept,
        is_read_later: options.is_read_later,
    }
}

// ---------------------------------------------------------------------------------------------
// Renderers

#[no_mangle]
pub extern "C" fn es_core_screen_proportion(width: i32, height: i32) -> f32 {
    core_renderers::screen_proportion(width, height)
}

#[no_mangle]
pub extern "C" fn es_core_screen_is_vertical(width: i32, height: i32) -> bool {
    core_renderers::is_vertical(width, height)
}

/// # Safety
/// `force_setting` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_screen_is_small(
    force_setting: Text,
    width: i32,
    height: i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    core_renderers::is_small_screen(unsafe { text_bytes(force_setting) }, width, height)
}

/// # Safety
/// `full_setting` and `force_setting` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_screen_fullscreen_menus(
    full_setting: Text,
    force_setting: Text,
    width: i32,
    height: i32,
) -> bool {
    // SAFETY: guaranteed by the caller
    let full_setting = unsafe { text_bytes(full_setting) };
    // SAFETY: guaranteed by the caller
    let force_setting = unsafe { text_bytes(force_setting) };
    core_renderers::full_screen_menus(full_setting, force_setting, width, height)
}

#[repr(C)]
pub struct ScreenResizeData {
    window_width: i32,
    window_height: i32,
    width: i32,
    height: i32,
    offset_x: i32,
    offset_y: i32,
}

#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_core_screen_resize(
    current_window_width: i32,
    current_window_height: i32,
    width: i32,
    height: i32,
    user_width: i32,
    user_height: i32,
    offset_x: i32,
    offset_y: i32,
    turns: i32,
    out: &mut ScreenResizeData,
) -> bool {
    let Some(resize) = core_renderers::resize_screen(
        current_window_width,
        current_window_height,
        width,
        height,
        user_width,
        user_height,
        offset_x,
        offset_y,
        turns,
    ) else {
        return false;
    };
    *out = ScreenResizeData {
        window_width: resize.window_width,
        window_height: resize.window_height,
        width: resize.width,
        height: resize.height,
        offset_x: resize.offset_x,
        offset_y: resize.offset_y,
    };
    true
}

#[no_mangle]
pub extern "C" fn es_core_screen_margin_changed(
    old_x: i32,
    old_y: i32,
    new_x: i32,
    new_y: i32,
) -> bool {
    core_renderers::margin_changed(old_x, old_y, new_x, new_y)
}

#[no_mangle]
pub extern "C" fn es_core_window_mode(is_windowed: bool, borderless: bool) -> WindowMode {
    core_renderers::window_mode(is_windowed, borderless)
}

#[no_mangle]
pub extern "C" fn es_core_window_maximized_size(
    is_maximized: bool,
    width: &mut i32,
    height: &mut i32,
) -> bool {
    let Some((max_width, max_height)) = core_renderers::maximized_size(is_maximized) else {
        return false;
    };
    *width = max_width;
    *height = max_height;
    true
}

#[no_mangle]
pub extern "C" fn es_core_window_should_center(
    is_windowed: bool,
    position_undefined: bool,
) -> bool {
    core_renderers::should_center_window(is_windowed, position_undefined)
}

#[no_mangle]
pub extern "C" fn es_core_window_apply_real_size(
    is_windowed: bool,
    pixels_ok: bool,
    pixel_width: i32,
    pixel_height: i32,
    window_width: i32,
    window_height: i32,
) -> bool {
    core_renderers::apply_real_size(
        is_windowed,
        pixels_ok,
        pixel_width,
        pixel_height,
        window_width,
        window_height,
    )
}

#[no_mangle]
pub extern "C" fn es_core_window_restore_position(
    is_windowed: bool,
    window_width: i32,
    window_height: i32,
) -> bool {
    core_renderers::restore_position(is_windowed, window_width, window_height)
}

#[no_mangle]
pub extern "C" fn es_core_window_reset_position(
    is_windowed: bool,
    has_display_mode: bool,
    window_width: i32,
    window_height: i32,
    mode_width: i32,
    mode_height: i32,
) -> bool {
    core_renderers::reset_window_position(
        is_windowed,
        has_display_mode,
        window_width,
        window_height,
        mode_width,
        mode_height,
    )
}

#[no_mangle]
pub extern "C" fn es_core_gl_first_version(is_es: bool) -> GlVersion {
    core_renderers::gl_first_version(is_es)
}

#[no_mangle]
pub extern "C" fn es_core_gl_next_version(
    is_es: bool,
    previous: GlVersion,
    next: &mut GlVersion,
) -> bool {
    let Some(version) = core_renderers::gl_next_version(is_es, previous) else {
        return false;
    };
    *next = version;
    true
}

#[no_mangle]
pub extern "C" fn es_core_gl_version_supported(
    is_es: bool,
    major: i32,
    minor: i32,
    profile_ok: bool,
) -> bool {
    core_renderers::gl_version_supported(is_es, major, minor, profile_ok)
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_gl_driver_name(is_es: bool, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(core_renderers::gl_driver_name(is_es).as_bytes()) };
}

/// # Safety
/// `error` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_gl_downgrade_message(
    previous: GlVersion,
    next: GlVersion,
    error: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let error = unsafe { text_bytes(error) };
    let message = core_renderers::gl_downgrade_message(previous, next, error);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&message) };
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_gl_mismatch_message(
    is_es: bool,
    major: i32,
    minor: i32,
    out: *mut c_void,
    append: Append,
) {
    let message = core_renderers::gl_mismatch_message(is_es, major, minor);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&message) };
}

#[no_mangle]
pub extern "C" fn es_core_vsync_attempt(vsync: bool, attempt: u32, interval: &mut i32) -> bool {
    let Some(value) = core_renderers::vsync_interval(vsync, attempt) else {
        return false;
    };
    *interval = value;
    true
}

/// # Safety
/// `path` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_renderer_uses_shader(
    vertex_count: usize,
    has_shader: bool,
    path: Text,
) -> bool {
    core_renderers::uses_custom_shader(
        vertex_count,
        has_shader,
        // SAFETY: guaranteed by the caller
        unsafe { text_bytes(path) },
    )
}

static FRAME: FrameState = FrameState::new();

#[no_mangle]
pub extern "C" fn es_core_frame_invalidate() {
    FRAME.invalidate();
}

#[no_mangle]
pub extern "C" fn es_core_frame_take_changed() -> bool {
    FRAME.take_changed()
}

// ---------------------------------------------------------------------------------------------
// ImageIO

/// # Safety
/// `src` has `src_pitch * src_height` bytes and `dst` has `dst_width * dst_height * 4` bytes.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_core_image_downscale_box(
    src: *const u8,
    src_pitch: usize,
    src_width: usize,
    src_height: usize,
    dst: *mut u8,
    dst_width: usize,
    dst_height: usize,
) {
    let src = if src.is_null() {
        &[]
    } else {
        let Some(length) = src_pitch.checked_mul(src_height) else {
            return;
        };
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(src, length) }
    };
    let dst = if dst.is_null() {
        &mut []
    } else {
        let Some(length) = dst_width
            .checked_mul(dst_height)
            .and_then(|count| count.checked_mul(4))
        else {
            return;
        };
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts_mut(dst, length) }
    };
    core_image::downscale_box(
        src, src_pitch, src_width, src_height, dst, dst_width, dst_height,
    );
}

#[no_mangle]
pub extern "C" fn es_core_image_can_resize_stb(
    src_width: usize,
    src_height: usize,
    src_pitch: usize,
    dst_width: usize,
    dst_height: usize,
) -> bool {
    core_image::can_resize_stb(src_width, src_height, src_pitch, dst_width, dst_height)
}

#[no_mangle]
pub extern "C" fn es_core_image_png_size_ok(size: usize) -> bool {
    core_image::png_size_ok(size)
}

#[no_mangle]
pub extern "C" fn es_core_image_png_source_ok(width: i32, height: i32) -> bool {
    core_image::png_source_ok(width, height)
}

#[repr(C)]
pub struct PngPlanData {
    width: i32,
    height: i32,
    resized: bool,
}

#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_core_image_png_plan(
    source_width: i32,
    source_height: i32,
    has_limit: bool,
    limit_width: f32,
    limit_height: f32,
    limit_covers: bool,
    screen_width: i32,
    screen_height: i32,
    out: &mut PngPlanData,
) -> bool {
    let limit = has_limit.then_some(Limit {
        size: (limit_width, limit_height),
        covers: limit_covers,
    });
    let Some(PngPlan {
        width,
        height,
        resized,
    }) = core_image::png_plan(
        source_width,
        source_height,
        limit,
        (screen_width, screen_height),
    )
    else {
        return false;
    };
    *out = PngPlanData {
        width,
        height,
        resized,
    };
    true
}

#[no_mangle]
pub extern "C" fn es_core_image_animation_step(
    sub_index: i32,
    animation_loaded: bool,
    frame_count: i32,
) -> core_image::AnimationStep {
    core_image::animation_step(sub_index, animation_loaded, frame_count)
}

#[no_mangle]
pub extern "C" fn es_core_image_try_png_fast_path(sub_index: i32) -> bool {
    core_image::try_png_fast_path(sub_index)
}

#[repr(C)]
pub struct MultiBitmapPlanData {
    total_frames: i32,
    frame_time: i32,
    has_animation: bool,
}

#[no_mangle]
pub extern "C" fn es_core_image_multi_bitmap_plan(
    frame_count: i32,
    first_delay: i32,
    out: &mut MultiBitmapPlanData,
) {
    let plan = core_image::multi_bitmap_plan(frame_count, first_delay);
    *out = MultiBitmapPlanData {
        total_frames: plan.total_frames,
        frame_time: plan.frame_time,
        has_animation: plan.has_animation,
    };
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn overflowing_image_sizes_do_nothing() {
        let src = [1u8; 4];
        let mut dst = [0u8; 4];
        // SAFETY: overflowing sizes return before the slices are made
        unsafe {
            es_core_image_downscale_box(src.as_ptr(), usize::MAX, 1, 2, dst.as_mut_ptr(), 1, 1);
            assert_eq!(dst, [0u8; 4]);
            es_core_image_downscale_box(src.as_ptr(), 1, 1, 1, dst.as_mut_ptr(), usize::MAX, 2);
            es_core_image_downscale_box(src.as_ptr(), 1, 1, 1, dst.as_mut_ptr(), 1, usize::MAX);
        }
        assert_eq!(dst, [0u8; 4]);
    }
}
