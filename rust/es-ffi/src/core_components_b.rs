//! The pure rules of the components of `es-core` that still have code in C++.

use crate::component_tree::Node;
use crate::fonts::Font;
use crate::text::{Append, Text};
use crate::texture_store::{shown, Texture};
use es_utils::activity_widget::{ActivityWidget, Item, Setup, Shape};
use es_utils::core_components_b as core;
use es_utils::status_bars::Side;
use std::ffi::c_void;

unsafe fn append_text(append: Option<Append>, out: *mut c_void, text: &[u8]) {
    if let Some(append) = append {
        if !out.is_null() {
            // SAFETY: the caller gives `out` and a function that accepts it
            unsafe { append(out, text.as_ptr(), text.len()) };
        }
    }
}

// ---------- Carousel ----------

/// # Safety
/// `text` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_kind(text: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::carousel_kind(unsafe { text.get() })
}

/// # Safety
/// `text` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_alignment(text: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::carousel_alignment(unsafe { text.get() })
}

/// # Safety
/// `text` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_image_source(text: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::carousel_image_source(unsafe { text.get() })
}

/// # Safety
/// `text` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_gradient_horizontal(text: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core::carousel_gradient_horizontal(unsafe { text.get() })
}

/// # Safety
/// `view` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_theme_size(
    view: Text,
    size: &[f32; 2],
    screen: &[f32; 2],
    out: &mut [f32; 2],
) {
    // SAFETY: guaranteed by the caller
    let is_gamecarousel = unsafe { view.get() } == b"gamecarousel";
    *out = core::carousel_theme_size(is_gamecarousel, *size, *screen);
}

#[no_mangle]
pub extern "C" fn es_carousel_shown(max_logo_count: f32) -> i32 {
    core::carousel_shown(max_logo_count)
}

#[no_mangle]
pub extern "C" fn es_carousel_side(vertical: bool, alignment: u8) -> u8 {
    core::carousel_side(vertical, alignment)
}

#[no_mangle]
pub extern "C" fn es_carousel_media_name(source: u8) -> Text {
    Text::from(core::carousel_media_name(source))
}

#[no_mangle]
pub extern "C" fn es_carousel_logo_as_image(source: u8, has_path: bool, path_exists: bool) -> bool {
    core::carousel_logo_as_image(source, has_path, path_exists)
}

#[no_mangle]
pub extern "C" fn es_carousel_logo_rotates_by_target(
    source: u8,
    size: &[f32; 2],
    logo: &[f32; 2],
) -> bool {
    core::carousel_logo_rotates_by_target(source, *size, *logo)
}

#[no_mangle]
pub extern "C" fn es_carousel_logo_origin(vertical: bool, alignment: u8, out: &mut [f32; 2]) {
    *out = core::carousel_logo_origin(vertical, alignment);
}

#[no_mangle]
pub extern "C" fn es_carousel_logo_position(
    logo: &[f32; 2],
    origin: &[f32; 2],
    out: &mut [f32; 2],
) {
    *out = core::carousel_logo_position(*logo, *origin);
}

#[no_mangle]
pub extern "C" fn es_carousel_logo_updated(
    index: i32,
    count: i32,
    start: i32,
    visible: i32,
    cursor: i32,
) -> bool {
    core::carousel_logo_updated(index, count, start, visible, cursor)
}

#[no_mangle]
pub extern "C" fn es_carousel_slides(move_carousel: bool, instant_power_saver: bool) -> bool {
    core::carousel_slides(move_carousel, instant_power_saver)
}

#[no_mangle]
pub extern "C" fn es_carousel_transition_duration(
    slides: bool,
    instant_transition: bool,
    speed: f32,
) -> i32 {
    core::carousel_transition_duration(slides, instant_transition, speed)
}

// ---------- Tiles of a grid ----------

/// # Safety
/// `text` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_tile_fit_from_theme(text: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::tile_fit_from_theme(unsafe { text.get() })
}

#[no_mangle]
pub extern "C" fn es_tile_default_size(screen: &[f32; 2], out: &mut [f32; 2]) {
    *out = core::tile_default_size(*screen);
}

/// # Safety
/// `path` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_tile_is_default_picture(is_default: bool, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core::tile_is_default_picture(is_default, unsafe { path.get() })
}

#[no_mangle]
pub extern "C" fn es_tile_padding_scales(padding: &[f32; 4]) -> bool {
    core::tile_padding_scales(*padding)
}

#[no_mangle]
pub extern "C" fn es_tile_label_visible(visible: bool, has_size: bool, size_height: f32) -> bool {
    core::tile_label_visible(visible, has_size, size_height)
}

#[no_mangle]
pub extern "C" fn es_tile_label_merged(has_pos: bool, has_size: bool, default_width: f32) -> bool {
    core::tile_label_merged(has_pos, has_size, default_width)
}

#[no_mangle]
pub extern "C" fn es_tile_largest_size(size: &[f32; 2], selected: &[f32; 2], out: &mut [f32; 2]) {
    *out = core::tile_largest_size(*size, *selected);
}

#[no_mangle]
pub extern "C" fn es_tile_label_shown(
    has_text: bool,
    visible: bool,
    is_default_picture: bool,
) -> bool {
    core::tile_label_shown(has_text, visible, is_default_picture)
}

#[no_mangle]
pub extern "C" fn es_tile_video_hides_picture(
    is_default_picture: bool,
    is_cover: bool,
    is_selected: bool,
    has_video: bool,
    playing: bool,
    fading: bool,
) -> bool {
    core::tile_video_hides_picture(
        is_default_picture,
        is_cover,
        is_selected,
        has_video,
        playing,
        fading,
    )
}

#[no_mangle]
pub extern "C" fn es_tile_slides(
    allow_animation: bool,
    showing: bool,
    allow_animations: bool,
    selected: bool,
    has_position: bool,
) -> bool {
    core::tile_slides(
        allow_animation,
        showing,
        allow_animations,
        selected,
        has_position,
    )
}

// ---------- Grids of pictures ----------

/// # Safety
/// `source` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_grid_image_source(source: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::grid_image_source(unsafe { source.get() })
}

#[no_mangle]
pub extern "C" fn es_grid_video_delay_allowed(delay: f32) -> bool {
    core::grid_video_delay_allowed(delay)
}

#[repr(C)]
pub struct GridScrollDirection {
    center: u8,
    is_vertical: bool,
}

/// # Safety
/// `direction` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_grid_scroll_direction(direction: Text) -> GridScrollDirection {
    // SAFETY: guaranteed by the caller
    let result = core::grid_scroll_direction(unsafe { direction.get() });
    GridScrollDirection {
        center: result.center,
        is_vertical: result.is_vertical,
    }
}

/// # Safety
/// `selection` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_grid_center_selection(selection: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::grid_center_selection(unsafe { selection.get() })
}

#[no_mangle]
pub extern "C" fn es_grid_scroll_loop(center: u8, has_loop: bool, is_loop: bool) -> bool {
    core::grid_scroll_loop(center, has_loop, is_loop)
}

#[no_mangle]
pub extern "C" fn es_grid_scaled_dimension(value: f32, screen: f32) -> f32 {
    core::grid_scaled_dimension(value, screen)
}

#[no_mangle]
pub extern "C" fn es_grid_auto_layout(
    layout: &[f32; 2],
    screen_proportion: f32,
    has_cell: bool,
    cell: f32,
    out: &mut [f32; 2],
) {
    *out = core::grid_auto_layout(*layout, screen_proportion, has_cell, cell);
}

#[no_mangle]
pub extern "C" fn es_grid_margin_scales(margin: &[f32; 2]) -> bool {
    core::grid_margin_scales(*margin)
}

#[no_mangle]
pub extern "C" fn es_grid_padding_scales(padding: &[f32; 4]) -> bool {
    core::grid_padding_scales(*padding)
}

/// # Safety
/// `order` points to `count` readable integers.
#[no_mangle]
pub unsafe extern "C" fn es_grid_cursor_after_order(
    order: *const i32,
    count: usize,
    cursor: i32,
) -> i32 {
    let order = if count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(order, count) }
    };
    core::grid_cursor_after_order(order, cursor)
}

/// # Safety
/// `label`, `out` and `append` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_grid_tile_label(
    label: Text,
    favorite: bool,
    has_favorite_media: bool,
    out: *mut c_void,
    append: Option<Append>,
) {
    // SAFETY: guaranteed by the caller
    let label = unsafe { label.get() };
    let result = core::tile_label(label, favorite, has_favorite_media);
    // SAFETY: guaranteed by the caller
    unsafe { append_text(append, out, &result) };
}

#[repr(C)]
pub struct GridTileMediaInput {
    label: Text,
    image_path: Text,
    marquee_path: Text,
    video_path: Text,
    default_logo_background: Text,
    default_game_texture: Text,
    default_folder_texture: Text,
    files_context: *mut c_void,
    file_exists: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    favorite: bool,
    has_favorite_media: bool,
    is_audio: bool,
    is_video: bool,
    preload_medias: bool,
    virtual_folder: bool,
    folder: bool,
    has_marquee: bool,
    is_min_size_tile: bool,
    allow_video: bool,
    image_source: u8,
}

#[repr(C)]
pub struct GridTileMediaOutput {
    label: *mut c_void,
    image: *mut c_void,
    marquee: *mut c_void,
    video: *mut c_void,
    force_marquee: *mut c_void,
    append: Option<Append>,
    image_is_default: bool,
    has_force_marquee: bool,
    force_empty_marquee: bool,
    update_marquee: bool,
    video_has_delay: bool,
}

/// # Safety
/// The texts of `input` are valid during the call, `file_exists` accepts `files_context`, and the output
/// pointers and `append` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_grid_tile_media(
    input: &GridTileMediaInput,
    output: &mut GridTileMediaOutput,
) {
    // SAFETY: guaranteed by the caller
    let label = unsafe { input.label.get() };
    // SAFETY: guaranteed by the caller
    let image_path = unsafe { input.image_path.get() };
    // SAFETY: guaranteed by the caller
    let marquee_path = unsafe { input.marquee_path.get() };
    // SAFETY: guaranteed by the caller
    let video_path = unsafe { input.video_path.get() };
    // SAFETY: guaranteed by the caller
    let default_logo_background = unsafe { input.default_logo_background.get() };
    // SAFETY: guaranteed by the caller
    let default_game_texture = unsafe { input.default_game_texture.get() };
    // SAFETY: guaranteed by the caller
    let default_folder_texture = unsafe { input.default_folder_texture.get() };
    let files_context = input.files_context;
    let file_exists = input.file_exists;
    let exists = |path: &[u8]| {
        file_exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(files_context, Text::from(path)) }
        })
    };
    let media = core::TileMediaInput {
        label,
        image_path,
        marquee_path,
        video_path,
        default_logo_background,
        default_game_texture,
        default_folder_texture,
        favorite: input.favorite,
        has_favorite_media: input.has_favorite_media,
        is_audio: input.is_audio,
        is_video: input.is_video,
        preload_medias: input.preload_medias,
        virtual_folder: input.virtual_folder,
        folder: input.folder,
        has_marquee: input.has_marquee,
        is_min_size_tile: input.is_min_size_tile,
        allow_video: input.allow_video,
        image_source: input.image_source,
    };
    let choice = core::tile_media(&media, exists);
    // SAFETY: guaranteed by the caller
    unsafe {
        append_text(output.append, output.label, &choice.label);
        append_text(output.append, output.image, &choice.image_path);
        append_text(output.append, output.marquee, &choice.marquee_path);
        append_text(output.append, output.video, &choice.video_path);
        if let Some(force_marquee) = &choice.force_marquee {
            append_text(output.append, output.force_marquee, force_marquee);
        }
    }
    output.image_is_default = choice.image_is_default;
    output.has_force_marquee = choice.force_marquee.is_some();
    output.force_empty_marquee = choice.force_empty_marquee;
    output.update_marquee = choice.update_marquee;
    output.video_has_delay = choice.video_has_delay;
}

// ---------- Videos ----------

/// # Safety
/// `source` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_video_snapshot_source(source: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::video_snapshot_source(unsafe { source.get() })
}

#[no_mangle]
pub extern "C" fn es_video_loops(has_loops: bool, loops: f32) -> i32 {
    core::video_loops(has_loops, loops)
}

#[no_mangle]
pub extern "C" fn es_clamp_unit(value: f32) -> f32 {
    core::clamp_unit(value)
}

#[no_mangle]
pub extern "C" fn es_video_show_snapshots(
    show_no_video: bool,
    show_delay: bool,
    start_delay: u32,
) -> bool {
    core::video_show_snapshots(show_no_video, show_delay, start_delay)
}

#[no_mangle]
pub extern "C" fn es_video_snapshot_visible(
    show_no_video: bool,
    path_empty: bool,
    is_delayed: bool,
    fade: f32,
    show_delay: bool,
) -> bool {
    core::video_snapshot_visible(show_no_video, path_empty, is_delayed, fade, show_delay)
}

#[no_mangle]
pub extern "C" fn es_vlc_audio_muted(
    play_audio: bool,
    screensaver_mode: bool,
    video_audio: bool,
    screensaver_video_mute: bool,
) -> bool {
    core::vlc_audio_muted(
        play_audio,
        screensaver_mode,
        video_audio,
        screensaver_video_mute,
    )
}

#[no_mangle]
pub extern "C" fn es_vlc_audio_fallback(
    width: u32,
    height: u32,
    is_audio: bool,
    play_audio: bool,
    screensaver_mode: bool,
    video_audio: bool,
) -> bool {
    core::vlc_audio_fallback(
        width,
        height,
        is_audio,
        play_audio,
        screensaver_mode,
        video_audio,
    )
}

#[no_mangle]
pub extern "C" fn es_vlc_start_time(
    has_playlist: bool,
    start_delay: u32,
    show_snapshot_delay: bool,
    show_snapshot_no_video: bool,
) -> bool {
    core::vlc_start_time(
        has_playlist,
        start_delay,
        show_snapshot_delay,
        show_snapshot_no_video,
    )
}

#[no_mangle]
pub extern "C" fn es_vlc_start_outcome(
    is_playing: bool,
    has_vlc: bool,
    video_previews: bool,
    path_empty: bool,
) -> u8 {
    core::vlc_start_outcome(is_playing, has_vlc, video_previews, path_empty)
}

#[no_mangle]
pub extern "C" fn es_vlc_update_stops(video_previews: bool, is_playing: bool) -> bool {
    core::vlc_update_stops(video_previews, is_playing)
}

#[no_mangle]
pub extern "C" fn es_vlc_parse_finished(
    is_parsing: bool,
    has_media: bool,
    parsed_status: bool,
) -> bool {
    core::vlc_parse_finished(is_parsing, has_media, parsed_status)
}

#[no_mangle]
pub extern "C" fn es_vlc_should_notify_started(
    has_shown_context: bool,
    is_playing: bool,
    is_waiting: bool,
) -> bool {
    core::vlc_should_notify_started(has_shown_context, is_playing, is_waiting)
}

#[no_mangle]
pub extern "C" fn es_vlc_loop_allowed(
    is_playing: bool,
    has_player: bool,
    has_media: bool,
    is_parsing: bool,
) -> bool {
    core::vlc_loop_allowed(is_playing, has_player, has_media, is_parsing)
}

#[repr(C)]
pub struct VlcLoopStep {
    current_loop: i32,
    stop: bool,
}

#[no_mangle]
pub extern "C" fn es_vlc_loop_step(loops: i32, current_loop: i32) -> VlcLoopStep {
    let result = core::vlc_loop_step(loops, current_loop);
    VlcLoopStep {
        current_loop: result.current_loop,
        stop: result.stop,
    }
}

#[no_mangle]
pub extern "C" fn es_vlc_idle(is_playing: bool, is_waiting: bool, is_delayed: bool) -> bool {
    core::vlc_idle(is_playing, is_waiting, is_delayed)
}

#[no_mangle]
pub extern "C" fn es_vlc_is_paused(
    is_playing: bool,
    is_waiting: bool,
    is_delayed: bool,
    has_media: bool,
) -> bool {
    core::vlc_is_paused(is_playing, is_waiting, is_delayed, has_media)
}

#[no_mangle]
pub extern "C" fn es_vlc_pause_plan(
    is_playing: bool,
    is_waiting: bool,
    is_delayed: bool,
    has_player: bool,
    has_media: bool,
) -> u8 {
    core::vlc_pause_plan(is_playing, is_waiting, is_delayed, has_player, has_media)
}

#[no_mangle]
pub extern "C" fn es_vlc_resume_plan(is_playing: bool, has_player: bool, has_media: bool) -> u8 {
    core::vlc_resume_plan(is_playing, has_player, has_media)
}

#[no_mangle]
pub extern "C" fn es_vlc_stop_needed(has_player: bool, has_media: bool, has_context: bool) -> bool {
    core::vlc_stop_needed(has_player, has_media, has_context)
}

#[no_mangle]
pub extern "C" fn es_vlc_resize_needed(has_texture: bool, width: u32, height: u32) -> bool {
    core::vlc_resize_needed(has_texture, width, height)
}

#[no_mangle]
pub extern "C" fn es_vlc_render_allowed(
    plays: bool,
    has_texture: bool,
    has_video_path: bool,
    same_path: bool,
    texture_loaded: bool,
) -> bool {
    core::vlc_render_allowed(
        plays,
        has_texture,
        has_video_path,
        same_path,
        texture_loaded,
    )
}

#[no_mangle]
pub extern "C" fn es_vlc_plays(is_playing: bool, has_context: bool, is_parsing: bool) -> bool {
    core::vlc_plays(is_playing, has_context, is_parsing)
}

#[no_mangle]
pub extern "C" fn es_vlc_has_effect(start_delay: u32, is_animated: bool, has_scale: bool) -> bool {
    core::vlc_has_effect(start_delay, is_animated, has_scale)
}

#[no_mangle]
pub extern "C" fn es_vlc_has_own_opacity(is_animated: bool, has_opacity: bool) -> bool {
    core::vlc_has_own_opacity(is_animated, has_opacity)
}

#[no_mangle]
pub extern "C" fn es_film_effect_scales(effect: u8) -> bool {
    core::film_effect_scales(effect)
}

#[no_mangle]
pub extern "C" fn es_vlc_on_show_pauses_storyboard(has_storyboard: bool, start_delay: u32) -> bool {
    core::vlc_on_show_pauses_storyboard(has_storyboard, start_delay)
}

#[no_mangle]
pub extern "C" fn es_round_corners_cut(radius: f32, shader_supports: bool) -> bool {
    core::round_corners_cut(radius, shader_supports)
}

#[no_mangle]
pub extern "C" fn es_vlc_optimize_bounds(screen: &[f32; 2], target: &[f32; 2], out: &mut [f32; 2]) {
    *out = core::vlc_optimize_bounds(*screen, *target);
}

// ---------- Status strip and battery ----------

#[repr(C)]
pub struct ActivityGeometry {
    spacing: f32,
    size: [f32; 2],
    position: [f32; 3],
}

#[no_mangle]
pub extern "C" fn es_activity_default_geometry(
    screen: &[i32; 2],
    players: i32,
) -> ActivityGeometry {
    let geometry = core::activity_default_geometry([screen[0] as f32, screen[1] as f32], players);
    ActivityGeometry {
        spacing: geometry.spacing,
        size: geometry.size,
        position: geometry.position,
    }
}

#[repr(C)]
pub struct ActivityPadStart {
    key_state: i32,
    timeout: i32,
}

#[no_mangle]
pub extern "C" fn es_activity_pad_press(is_hotkey: bool) -> ActivityPadStart {
    let result = core::activity_pad_press(is_hotkey);
    ActivityPadStart {
        key_state: result.key_state,
        timeout: result.timeout,
    }
}

#[repr(C)]
pub struct ActivityPadTick {
    key_state: i32,
    timeout: i32,
}

#[no_mangle]
pub extern "C" fn es_activity_pad_tick(
    key_state: i32,
    timeout: i32,
    delta: i32,
) -> ActivityPadTick {
    let result = core::activity_pad_tick(key_state, timeout, delta);
    ActivityPadTick {
        key_state: result.key_state,
        timeout: result.timeout,
    }
}

#[no_mangle]
pub extern "C" fn es_activity_side(alignment: u8) -> u8 {
    core::activity_side(alignment)
}

#[no_mangle]
pub extern "C" fn es_activity_font_size(height: f32, small_screen: bool) -> f32 {
    core::activity_font_size(height, small_screen)
}

#[repr(C)]
pub struct ActivityPadInput {
    present: bool,
    battery_level: i32,
    is_wheel: bool,
    key_state: i32,
}

#[repr(C)]
pub struct ActivityGunInput {
    is_mouse: bool,
    is_down: bool,
}

#[repr(C)]
pub struct ActivityItemChoice {
    picture: u8,
    color: u8,
    shape: u8,
    text_kind: u8,
    text_value: i32,
}

#[repr(C)]
pub struct ActivityItemsInput {
    view: u32,
    show_controller_activity: bool,
    show_controller_battery: bool,
    show_network: bool,
    network_connected: bool,
    plane_mode_enabled: bool,
    has_plane_mode_image: bool,
    has_network_image: bool,
    battery_has: bool,
    battery_level: i32,
    has_battery_image: bool,
    show_battery: Text,
    pads: *const ActivityPadInput,
    pad_count: usize,
    guns: *const ActivityGunInput,
    gun_count: usize,
}

/// # Safety
/// `input` is valid during the call, its lists point to their counts of items and its text is valid.
unsafe fn activity_choices(input: &ActivityItemsInput) -> Vec<core::ActivityItemChoice> {
    // SAFETY: guaranteed by the caller
    let show_battery = unsafe { input.show_battery.get() };
    let pads: Vec<core::ActivityPadInput> = if input.pad_count == 0 {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller
        let items = unsafe { std::slice::from_raw_parts(input.pads, input.pad_count) };
        items
            .iter()
            .map(|pad| core::ActivityPadInput {
                present: pad.present,
                battery_level: pad.battery_level,
                is_wheel: pad.is_wheel,
                key_state: pad.key_state,
            })
            .collect()
    };
    let guns: Vec<core::ActivityGunInput> = if input.gun_count == 0 {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller
        let items = unsafe { std::slice::from_raw_parts(input.guns, input.gun_count) };
        items
            .iter()
            .map(|gun| core::ActivityGunInput {
                is_mouse: gun.is_mouse,
                is_down: gun.is_down,
            })
            .collect()
    };
    let settings = core::ActivityItemsInput {
        view: input.view,
        show_controller_activity: input.show_controller_activity,
        show_controller_battery: input.show_controller_battery,
        show_network: input.show_network,
        network_connected: input.network_connected,
        planemode_enabled: input.plane_mode_enabled,
        has_planemode_image: input.has_plane_mode_image,
        has_network_image: input.has_network_image,
        battery_has: input.battery_has,
        battery_level: input.battery_level,
        has_battery_image: input.has_battery_image,
        show_battery,
    };
    core::activity_items(&settings, &pads, &guns)
}

/// # Safety
/// `input` is valid during the call, its lists point to their counts of items, its text is valid, and
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_activity_items(
    input: &ActivityItemsInput,
    out: *mut c_void,
    add: Option<unsafe extern "C" fn(*mut c_void, *const ActivityItemChoice)>,
) {
    // SAFETY: guaranteed by the caller
    let items = unsafe { activity_choices(input) };
    if let Some(add) = add {
        for item in items {
            let choice = ActivityItemChoice {
                picture: item.picture,
                color: item.color,
                shape: item.shape,
                text_kind: item.text_kind,
                text_value: item.text_value,
            };
            // SAFETY: guaranteed by the caller
            unsafe { add(out, &choice) };
        }
    }
}

/// # Safety
/// `input` is valid during the call, its lists point to their counts of items and its text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_activity_has_text(input: &ActivityItemsInput) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { activity_choices(input) }
        .iter()
        .any(core::ActivityItemChoice::has_text)
}

/// # Safety
/// `component`, `font`, `input`, `pictures` (six pictures) and `colors` (three colors) are valid during the call.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_activity_apply(
    component: &mut Node,
    font: Option<&Font>,
    spacing: f32,
    color_shift: u32,
    side: u8,
    debug_image: bool,
    input: &ActivityItemsInput,
    pictures: *const *const Texture,
    colors: &[u32; 3],
) {
    // SAFETY: guaranteed by the caller
    let choices = unsafe { activity_choices(input) };
    let mut items = Vec::with_capacity(choices.len());
    for choice in choices {
        let picture = if pictures.is_null() || usize::from(choice.picture) >= 6 {
            None
        } else {
            // SAFETY: the caller gives six picture pointers for the call
            let pointer = unsafe { *pictures.add(usize::from(choice.picture)) };
            if pointer.is_null() {
                None
            } else {
                // SAFETY: the picture is valid during the call
                shown(Some(unsafe { &*pointer }))
            }
        };
        let color = colors.get(usize::from(choice.color)).copied().unwrap_or(0);
        items.push(Item {
            picture,
            color,
            shape: match choice.shape {
                1 => Shape::Square,
                2 => Shape::Round,
                _ => Shape::None,
            },
            text: choice.text(),
        });
    }
    let setup = Setup {
        side: match side {
            1 => Side::Center,
            2 => Side::Right,
            _ => Side::Left,
        },
        spacing,
        debug_image,
        color_shift,
    };
    let (widget, _) = component.widget::<ActivityWidget>();
    widget.set(font.map(Font::pen), setup, items);
}

#[repr(C)]
pub struct BatteryIndicatorPlace {
    position: [f32; 2],
    size: [f32; 2],
}

#[no_mangle]
pub extern "C" fn es_battery_indicator_place(
    screen: &[f32; 2],
    small_screen: bool,
) -> BatteryIndicatorPlace {
    let place = core::battery_indicator_place(*screen, small_screen);
    BatteryIndicatorPlace {
        position: place.position,
        size: place.size,
    }
}

#[repr(C)]
pub struct BatteryChangePlan {
    apply: bool,
    clear_battery: bool,
    reset_font: bool,
    reset_picture: bool,
}

#[no_mangle]
pub extern "C" fn es_battery_change_plan(
    has_battery_view: bool,
    old_has: bool,
    old_charging: bool,
    old_level: i32,
    new_has: bool,
    new_charging: bool,
    new_level: i32,
) -> BatteryChangePlan {
    let plan = core::battery_change_plan(
        has_battery_view,
        old_has,
        old_charging,
        old_level,
        new_has,
        new_charging,
        new_level,
    );
    BatteryChangePlan {
        apply: plan.apply,
        clear_battery: plan.clear_battery,
        reset_font: plan.reset_font,
        reset_picture: plan.reset_picture,
    }
}

// ---------- Frames and notifications ----------

#[repr(C)]
pub struct FrameBehindPlan {
    left: f32,
    top: f32,
    width: f32,
    height: f32,
    x: i32,
    y: i32,
    w: i32,
    h: i32,
    clip_left: i32,
    clip_top: i32,
    clip_width: i32,
    clip_height: i32,
}

#[no_mangle]
pub extern "C" fn es_frame_behind_plan(
    rect: &[i32; 4],
    corner: &[f32; 2],
    screen: &[i32; 2],
) -> FrameBehindPlan {
    let plan = core::frame_behind_plan(*rect, *corner, *screen);
    FrameBehindPlan {
        left: plan.left,
        top: plan.top,
        width: plan.width,
        height: plan.height,
        x: plan.x,
        y: plan.y,
        w: plan.w,
        h: plan.h,
        clip_left: plan.clip_left,
        clip_top: plan.clip_top,
        clip_width: plan.clip_width,
        clip_height: plan.clip_height,
    }
}

#[no_mangle]
pub extern "C" fn es_frame_behind_forgets(kept: bool, animated: bool) -> bool {
    core::frame_behind_forgets(kept, animated)
}

#[no_mangle]
pub extern "C" fn es_nine_patch_padding_scales(padding: &[f32; 4]) -> bool {
    core::nine_patch_padding_scales(*padding)
}

#[no_mangle]
pub extern "C" fn es_async_notification_position(
    screen: &[f32; 2],
    size: &[f32; 2],
    out: &mut [f32; 2],
) {
    *out = core::async_notification_position(*screen, *size);
}

#[no_mangle]
pub extern "C" fn es_volume_info_position(screen: &[f32; 2], out: &mut [f32; 2]) {
    *out = core::volume_info_position(*screen);
}

// ---------- Small rules of the other components ----------

#[no_mangle]
pub extern "C" fn es_switch_text_value(is_on: bool, has_auto: bool, is_auto: bool) -> u8 {
    core::switch_text_value(is_on, has_auto, is_auto)
}

#[repr(C)]
pub struct SwitchSetValue {
    is_auto: bool,
    update_on: bool,
    is_on: bool,
}

/// # Safety
/// `value` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_switch_set_value(has_auto: bool, value: Text) -> SwitchSetValue {
    // SAFETY: guaranteed by the caller
    let result = core::switch_set_value(has_auto, unsafe { value.get() });
    SwitchSetValue {
        is_auto: result.is_auto,
        update_on: result.update_on,
        is_on: result.is_on,
    }
}

#[no_mangle]
pub extern "C" fn es_switch_say_choice(is_on: bool, has_auto: bool, is_auto: bool) -> u8 {
    core::switch_say_choice(is_on, has_auto, is_auto)
}

#[no_mangle]
pub extern "C" fn es_button_press_allowed(enabled: bool, has_function: bool) -> bool {
    core::button_press_allowed(enabled, has_function)
}

#[no_mangle]
pub extern "C" fn es_slider_width(screen_width: f32, small_screen: bool) -> f32 {
    core::slider_width(screen_width, small_screen)
}

/// # Safety
/// `path` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_image_is_template_path(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core::image_is_template_path(unsafe { path.get() })
}

/// # Safety
/// `extension` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_image_playlist_kind(extension: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::image_playlist_kind(unsafe { extension.get() })
}

#[no_mangle]
pub extern "C" fn es_image_load_choice(
    path_empty: bool,
    check_file_exists: bool,
    path_exists: bool,
    default_nonempty: bool,
    default_exists: bool,
    playlist_has_cache: bool,
) -> u8 {
    core::image_load_choice(
        path_empty,
        check_file_exists,
        path_exists,
        default_nonempty,
        default_exists,
        playlist_has_cache,
    )
}

/// # Safety
/// `path`, `default_path` and `file_exists` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_image_load_file_choice(
    path: Text,
    check_file_exists: bool,
    default_path: Text,
    playlist_has_cache: bool,
    context: *mut c_void,
    file_exists: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    // SAFETY: guaranteed by the caller
    let default_path = unsafe { default_path.get() };
    let input = core::ImageLoadInput {
        path,
        check_file_exists,
        default_path,
        playlist_has_cache,
    };
    core::image_load_file_choice(&input, |candidate| {
        file_exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, Text::from(candidate)) }
        })
    })
}

#[no_mangle]
pub extern "C" fn es_image_can_wait(is_loaded_first: bool, dynamic: bool, fades: bool) -> bool {
    core::image_can_wait(is_loaded_first, dynamic, fades)
}

/// # Safety
/// The texts are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_image_default_path_shown(
    old_default: Text,
    new_path: Text,
    path_empty: bool,
    new_path_exists: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let old_default = unsafe { old_default.get() };
    // SAFETY: guaranteed by the caller
    let new_path = unsafe { new_path.get() };
    core::image_default_path_shown(old_default, new_path, path_empty, new_path_exists)
}

#[repr(C)]
pub struct PlaylistTick {
    advance: bool,
    timer: f32,
}

#[no_mangle]
pub extern "C" fn es_playlist_tick(timer: f32, delta: i32, delay: i32) -> PlaylistTick {
    let result = core::playlist_tick(timer, delta, delay);
    PlaylistTick {
        advance: result.advance,
        timer: result.timer,
    }
}

#[no_mangle]
pub extern "C" fn es_text_horizontal_side(alignment: u8) -> i8 {
    core::text_horizontal_side(alignment)
}

#[no_mangle]
pub extern "C" fn es_text_vertical_side(alignment: u8) -> i8 {
    core::text_vertical_side(alignment)
}

/// # Safety
/// `value` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_text_auto_scroll_mode(value: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::text_auto_scroll_mode(unsafe { value.get() })
}

/// # Safety
/// `value` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_text_multi_line_mode(value: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::text_multi_line_mode(unsafe { value.get() })
}

/// # Safety
/// `text` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_text_single_line_length(text: Text, single_line: bool) -> usize {
    // SAFETY: guaranteed by the caller
    core::text_single_line_length(unsafe { text.get() }, single_line)
}

/// # Safety
/// The texts are valid during the call, and `out_path` and `append` accept the result path.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_text_font_choice(
    path: Text,
    size: i32,
    has_font: bool,
    current_size: i32,
    current_path: Text,
    default_path: Text,
    medium_size: i32,
    out_size: &mut i32,
    out_path: *mut c_void,
    append: Option<Append>,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    // SAFETY: guaranteed by the caller
    let current_path = unsafe { current_path.get() };
    // SAFETY: guaranteed by the caller
    let default_path = unsafe { default_path.get() };
    let (chosen_size, chosen_path) = core::text_font_choice(
        path,
        size,
        has_font,
        current_size,
        current_path,
        default_path,
        medium_size,
    );
    *out_size = chosen_size;
    // SAFETY: guaranteed by the caller
    unsafe { append_text(append, out_path, &chosen_path) };
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_align_horizontal_from_theme(name: Text) -> i8 {
    // SAFETY: guaranteed by the caller
    core::align_horizontal_from_theme(unsafe { name.get() })
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_align_vertical_from_theme(name: Text) -> i8 {
    // SAFETY: guaranteed by the caller
    core::align_vertical_from_theme(unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_help_hit_area(
    rect: &[i32; 4],
    has_font: bool,
    font_height: f32,
    screen_height: i32,
    position_y: f32,
    out: &mut [i32; 4],
) {
    *out = core::help_hit_area(*rect, has_font, font_height, screen_height, position_y);
}
