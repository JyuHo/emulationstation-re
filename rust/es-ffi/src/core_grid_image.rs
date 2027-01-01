//! The pure rules of the grid tiles, pictures, videos and animations of `es-core` that stay
//! around their C++ objects.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::animation;
use es_utils::carousel_component;
use es_utils::component::Pair;
use es_utils::core_grid_image::{self as core, GameMediaHost};
use es_utils::video::Playback;
use std::ffi::c_void;

type PathExists = unsafe extern "C" fn(*mut c_void, Text) -> bool;

// ---------- Tiles of a grid ----------

/// # Safety
/// The arrays are valid during the call.
#[no_mangle]
pub extern "C" fn es_tile_legacy_picture(
    place: &Pair,
    size: &Pair,
    fit: u8,
    is_default: bool,
) -> core::LegacyPicture {
    core::legacy_picture(*place, *size, fit, is_default)
}

#[no_mangle]
pub extern "C" fn es_tile_label_font_size(
    font_size: f32,
    screen_width: i32,
    screen_height: i32,
) -> f32 {
    core::label_font_size(font_size, [screen_width as f32, screen_height as f32])
}

#[no_mangle]
pub extern "C" fn es_tile_force_marquee(
    has_standard_marquee: bool,
    path_empty: bool,
    has_picture: bool,
) -> core::ForceMarquee {
    core::force_marquee(has_standard_marquee, path_empty, has_picture)
}

/// `EsGameMediaHost` of `es_rust_core_grid_image.h`.
#[repr(C)]
pub struct GameMediaCallbacks {
    context: *mut c_void,
    child_count: unsafe extern "C" fn(*mut c_void, *mut c_void) -> usize,
    child: unsafe extern "C" fn(*mut c_void, *mut c_void, usize) -> *mut c_void,
    is_visible: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    path_binding: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut c_void, Append) -> bool,
    image_has_image: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    video_has_path: unsafe extern "C" fn(*mut c_void, *mut c_void) -> bool,
    shown_size: unsafe extern "C" fn(*mut c_void, *mut c_void, *mut f32),
}

struct MediaHost<'a> {
    callbacks: &'a GameMediaCallbacks,
}

impl GameMediaHost for MediaHost<'_> {
    type Node = *mut c_void;

    fn child_count(&mut self, node: *mut c_void) -> usize {
        // SAFETY: the caller guarantees its callbacks accept its context and nodes.
        unsafe { (self.callbacks.child_count)(self.callbacks.context, node) }
    }

    fn child(&mut self, node: *mut c_void, index: usize) -> *mut c_void {
        // SAFETY: the caller guarantees its callbacks accept its context and nodes.
        unsafe { (self.callbacks.child)(self.callbacks.context, node, index) }
    }

    fn is_visible(&mut self, node: *mut c_void) -> bool {
        // SAFETY: the caller guarantees its callbacks accept its context and nodes.
        unsafe { (self.callbacks.is_visible)(self.callbacks.context, node) }
    }

    fn path_binding(&mut self, node: *mut c_void) -> Option<Vec<u8>> {
        let mut out = Vec::new();
        // SAFETY: the caller guarantees its callbacks accept its context, nodes and appends to `out`.
        let found = unsafe {
            (self.callbacks.path_binding)(
                self.callbacks.context,
                node,
                (&mut out as *mut Vec<u8>).cast(),
                append_to_vec,
            )
        };
        found.then_some(out)
    }

    fn image_has_image(&mut self, node: *mut c_void) -> bool {
        // SAFETY: the caller guarantees its callbacks accept its context and nodes.
        unsafe { (self.callbacks.image_has_image)(self.callbacks.context, node) }
    }

    fn video_has_path(&mut self, node: *mut c_void) -> bool {
        // SAFETY: the caller guarantees its callbacks accept its context and nodes.
        unsafe { (self.callbacks.video_has_path)(self.callbacks.context, node) }
    }

    fn shown_size(&mut self, node: *mut c_void) -> Pair {
        let mut out = [0.0; 2];
        // SAFETY: the caller guarantees its callbacks accept its context, nodes and two floats.
        unsafe {
            (self.callbacks.shown_size)(self.callbacks.context, node, out.as_mut_ptr());
        }
        out
    }
}

/// # Safety
/// `root` is valid, `host` gives callbacks that accept its context and valid nodes, and they do not
/// keep `root` or the host after the call.
#[no_mangle]
pub unsafe extern "C" fn es_tile_find_game_media(
    root: *mut c_void,
    host: &GameMediaCallbacks,
) -> *mut c_void {
    if root.is_null() {
        return std::ptr::null_mut();
    }
    let mut host = MediaHost { callbacks: host };
    core::find_game_media(root, &mut host).unwrap_or(std::ptr::null_mut())
}

/// # Safety
/// `value` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_tile_favorite_binding(value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core::favorite_binding(unsafe { value.get() })
}

#[no_mangle]
pub extern "C" fn es_tile_force_size(size: &Pair, selected_zoom: f32, out: &mut Pair) {
    *out = core::force_size(*size, selected_zoom);
}

#[no_mangle]
pub extern "C" fn es_tile_theme_padding(padding: &[f32; 4], screen: &Pair, out: &mut [f32; 4]) {
    *out = core::theme_padding(*padding, *screen);
}

/// # Safety
/// `mode` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_tile_selection_around_picture(mode: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core::selection_around_picture(unsafe { mode.get() })
}

#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_tile_theme_background_colors(
    current_center: u32,
    current_edge: u32,
    has_color: bool,
    color: u32,
    has_center: bool,
    center_color: u32,
    has_edge: bool,
    edge_color: u32,
    out: &mut [u32; 2],
) {
    let (center, edge) = core::theme_background_colors(
        current_center,
        current_edge,
        has_color,
        color,
        has_center,
        center_color,
        has_edge,
        edge_color,
    );
    *out = [center, edge];
}

#[no_mangle]
pub extern "C" fn es_tile_theme_picture_colors(
    current_color: u32,
    current_color_end: u32,
    has_color: bool,
    color: u32,
    has_color_end: bool,
    color_end: u32,
    out: &mut [u32; 2],
) {
    let (first, second) = core::theme_picture_colors(
        current_color,
        current_color_end,
        has_color,
        color,
        has_color_end,
        color_end,
    );
    *out = [first, second];
}

#[no_mangle]
pub extern "C" fn es_tile_picture_size_mode(
    has_size: bool,
    has_min_size: bool,
    has_max_size: bool,
) -> i8 {
    core::picture_size_mode(has_size, has_min_size, has_max_size)
}

#[no_mangle]
pub extern "C" fn es_tile_nine_patch_visible(has_visible: bool, visible: bool) -> bool {
    core::nine_patch_visible(has_visible, visible)
}

// ---------- Pictures, shaders and properties ----------

/// # Safety
/// `name` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_shader_parameter_name(
    name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    match core::shader_parameter_name(name) {
        Some(parameter) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(parameter) };
            true
        }
        None => false,
    }
}

/// # Safety
/// `value` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_shader_parameter_float(has_value: bool, value: Text) -> f32 {
    // SAFETY: guaranteed by the caller
    core::shader_parameter_float(has_value, unsafe { value.get() })
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_shader_parameter_text(
    value: f64,
    out: *mut c_void,
    append: Append,
) {
    let text = core::shader_parameter_text(value);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) };
}

#[no_mangle]
pub extern "C" fn es_core_shader_enabled(value: f64) -> bool {
    core::shader_enabled(value)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_core_shader_merge_parameter(
    previous_path: Text,
    current_path: Text,
    current_value: Text,
    has_previous: bool,
    previous_value: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (previous_path, current_path, current_value) =
        unsafe { (previous_path.get(), current_path.get(), current_value.get()) };
    let previous_value = if has_previous {
        // SAFETY: guaranteed by the caller
        Some(unsafe { previous_value.get() })
    } else {
        None
    };
    match core::merge_shader_parameter(previous_path, current_path, current_value, previous_value) {
        Some(value) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(value) };
            true
        }
        None => false,
    }
}

#[no_mangle]
pub extern "C" fn es_core_property_scale(
    has_parent: bool,
    parent: &Pair,
    screen: &Pair,
    out: &mut Pair,
) {
    *out = core::property_scale(has_parent, *parent, *screen);
}

#[no_mangle]
pub extern "C" fn es_core_property_relative_size(size: &Pair, scale: &Pair, out: &mut Pair) {
    *out = core::relative_size(*size, *scale);
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_image_path_property(name: Text, is_string: bool) -> u8 {
    // SAFETY: guaranteed by the caller
    core::image_path_property(unsafe { name.get() }, is_string)
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_image_property_get(name: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::image_property_get(unsafe { name.get() })
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_image_property_set(
    name: Text,
    value_type: u8,
) -> core::ImageSetPlan {
    // SAFETY: guaranteed by the caller
    core::image_property_set(unsafe { name.get() }, value_type)
}

/// # Safety
/// `name` is valid during the call.
#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub unsafe extern "C" fn es_core_image_size_property(
    name: Text,
    value_type: u8,
    float_value: f64,
    pair: &Pair,
    scale: &Pair,
    current_target: &Pair,
) -> core::SizeProperty {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    core::image_size_property(
        name,
        value_type,
        float_value,
        Some(*pair),
        *scale,
        *current_target,
    )
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_image_shader_binding(
    name: Text,
    is_string: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    match core::image_shader_binding(name, is_string) {
        Some(binding) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&binding) };
            true
        }
        None => false,
    }
}

/// # Safety
/// `path` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_image_theme_path(
    has_path: bool,
    path: Text,
    has_playlist: bool,
    default_nonempty: bool,
) -> core::ImageThemePath {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    core::image_theme_path(has_path, path, has_playlist, default_nonempty)
}

/// # Safety
/// The texts are valid, and `exists` accepts `context` when it is called.
#[no_mangle]
pub unsafe extern "C" fn es_core_image_default_path_shown(
    old_default: Text,
    new_path: Text,
    path_empty: bool,
    context: *mut c_void,
    exists: Option<PathExists>,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (old_default, new_path) = unsafe { (old_default.get(), new_path.get()) };
    core::image_default_path_shown(old_default, new_path, path_empty, |candidate| {
        exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, Text::from(candidate)) }
        })
    })
}

// ---------- Videos ----------

#[no_mangle]
pub extern "C" fn es_core_video_default_config() -> core::VideoConfig {
    core::default_video_config()
}

#[no_mangle]
pub extern "C" fn es_core_video_starts_top_window(gui_stack_size: u32) -> bool {
    core::starts_top_window(gui_stack_size)
}

/// # Safety
/// `path` is valid, and `exists` accepts `context` when it is called.
#[no_mangle]
pub unsafe extern "C" fn es_core_video_theme_path(
    has_path: bool,
    path: Text,
    default_nonempty: bool,
    context: *mut c_void,
    exists: Option<PathExists>,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    core::video_theme_path(has_path, path, default_nonempty, |candidate| {
        exists.is_some_and(|callback| {
            // SAFETY: guaranteed by the caller
            unsafe { callback(context, Text::from(candidate)) }
        })
    })
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_video_property_plan(
    has_storyboard: bool,
    snapshot_storyboard: bool,
    value_type: u8,
    name: Text,
) -> core::VideoPropertyPlan {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    core::video_property_plan(has_storyboard, snapshot_storyboard, value_type, name)
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_video_property_path(
    path: Text,
    exists: bool,
    default_path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (path, default_path) = unsafe { (path.get(), default_path.get()) };
    let chosen = core::video_property_path(path, exists, default_path);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&chosen) };
}

#[no_mangle]
pub extern "C" fn es_core_video_set_enabled(playback: &mut Playback, enabled: bool) -> u8 {
    core::set_video_enabled(playback, enabled)
}

#[no_mangle]
pub extern "C" fn es_core_video_snapshot_draws(t: f32) -> bool {
    core::snapshot_draws(t)
}

#[no_mangle]
pub extern "C" fn es_core_video_snapshot_paint(
    t: f32,
    own_opacity: u8,
    has_scale_property: bool,
    component_scale: f32,
    is_playing: bool,
    scale_snapshot: bool,
) -> core::SnapshotPaint {
    core::snapshot_paint(
        t,
        own_opacity,
        has_scale_property,
        component_scale,
        is_playing,
        scale_snapshot,
    )
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_video_vlc_property_get(name: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    core::video_vlc_property_get(unsafe { name.get() })
}

/// # Safety
/// `name` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_core_video_vlc_property_set(name: Text, value_type: u8) -> u8 {
    // SAFETY: guaranteed by the caller
    core::video_vlc_property_set(unsafe { name.get() }, value_type)
}

// ---------- Carousel templates ----------

/// # Safety
/// `xml` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_template_xml(
    xml: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let data = carousel_component::template_xml(unsafe { xml.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&data) };
}

/// `EsCarouselTemplateMenu` of `es_rust_core_grid_image.h`.
#[repr(C)]
pub struct CarouselTemplateMenu {
    text_color: u32,
    text_selected_color: u32,
    text_font_path: Text,
    text_font_size: i32,
    text_small_color: u32,
    text_small_font_path: Text,
    text_small_font_size: i32,
    text_small_selected_color: u32,
    screen: [i32; 2],
}

/// # Safety
/// The texts of `menu` are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_component_template_menu(
    menu: &CarouselTemplateMenu,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Text, Text),
) {
    // SAFETY: guaranteed by the caller
    let (text_font_path, text_small_font_path) =
        unsafe { (menu.text_font_path.get(), menu.text_small_font_path.get()) };
    let variables =
        carousel_component::template_menu_variables(&carousel_component::TemplateMenu {
            text_color: menu.text_color,
            text_selected_color: menu.text_selected_color,
            text_font_path,
            text_font_size: menu.text_font_size,
            text_small_color: menu.text_small_color,
            text_small_selected_color: menu.text_small_selected_color,
            text_small_font_path,
            text_small_font_size: menu.text_small_font_size,
            screen: menu.screen,
        });
    for (key, value) in variables {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                out,
                Text::from(key.as_slice()),
                Text::from(value.as_slice()),
            );
        }
    }
}

// ---------- Animations ----------

#[no_mangle]
pub extern "C" fn es_animation_controller_delay(
    time: i32,
    delta_time: i32,
) -> animation::DelayStep {
    animation::controller_delay(time, delta_time)
}

#[no_mangle]
pub extern "C" fn es_animation_controller_progress(
    time: i32,
    duration: i32,
    reverse: bool,
) -> animation::ControllerProgress {
    animation::controller_progress(time, duration, reverse)
}
