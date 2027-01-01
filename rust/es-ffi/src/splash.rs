//! The splash screen.

use crate::text::{Append, Text};
use es_utils::splash::{self, Bucket, Defaults, Label, Layout, Progress, RenderPlan, ThemeChoice};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_splash_defaults() -> Defaults {
    splash::defaults()
}

/// "fullScreen": the splash shown while ES starts, false for the one of a game.
///
/// # Safety
/// `out` accepts what `append` adds during the call.
#[no_mangle]
pub unsafe extern "C" fn es_splash_theme_resource_name(
    fullscreen: bool,
    out: *mut c_void,
    append: Append,
) {
    let name = splash::theme_resource_name(fullscreen);
    // SAFETY: guaranteed by the caller
    unsafe { append(out, name.as_ptr(), name.len()) };
}

/// The splash file in the folder of a theme set.
///
/// # Safety
/// `path` is valid during the call, and `out` accepts what `append` adds during the call.
#[no_mangle]
pub unsafe extern "C" fn es_splash_theme_set_file(
    fullscreen: bool,
    path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    let file = splash::theme_set_file(fullscreen, path);
    // SAFETY: guaranteed by the caller
    unsafe { append(out, file.as_ptr(), file.len()) };
}

#[no_mangle]
pub extern "C" fn es_splash_theme_choice(
    theme_set_found: bool,
    theme_set_file_exists: bool,
    default_file_exists: bool,
    old_by_default: bool,
) -> ThemeChoice {
    splash::theme_choice(
        theme_set_found,
        theme_set_file_exists,
        default_file_exists,
        old_by_default,
    )
}

/// If the background of the theme replaces the image of the splash.
///
/// # Safety
/// `path` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_splash_theme_background_path(
    has_path: bool,
    path: Text,
    file_exists: bool,
) -> bool {
    if !has_path {
        return false;
    }
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    splash::background_path_usable(true, path, file_exists)
}

#[no_mangle]
pub extern "C" fn es_splash_layout(
    fullscreen: bool,
    old_layout: bool,
    has_theme_background: bool,
    has_linear_smooth: bool,
    linear_smooth: bool,
    screen_width: i32,
    screen_height: i32,
) -> Layout {
    splash::layout(
        fullscreen,
        old_layout,
        has_theme_background,
        has_linear_smooth,
        linear_smooth,
        screen_width,
        screen_height,
    )
}

#[no_mangle]
pub extern "C" fn es_splash_label(
    old_layout: bool,
    fullscreen: bool,
    has_theme_label: bool,
    screen_width: i32,
    screen_height: i32,
) -> Label {
    splash::label(
        old_layout,
        fullscreen,
        has_theme_label,
        screen_width,
        screen_height,
    )
}

#[no_mangle]
pub extern "C" fn es_splash_progress(
    screen_width: i32,
    screen_height: i32,
    old_layout: bool,
    has_theme_progressbar: bool,
    has_theme_active: bool,
) -> Progress {
    splash::progress(
        screen_width,
        screen_height,
        old_layout,
        has_theme_progressbar,
        has_theme_active,
    )
}

#[no_mangle]
pub extern "C" fn es_splash_progress_round_corners(
    has_theme_progressbar: bool,
    theme_round_corners: f32,
) -> f32 {
    splash::progress_round_corners(has_theme_progressbar, theme_round_corners)
}

#[no_mangle]
pub extern "C" fn es_splash_background_color(has_color: bool, color: u32) -> u32 {
    splash::background_color(has_color, color)
}

#[allow(clippy::too_many_arguments)]
#[no_mangle]
pub extern "C" fn es_splash_render(
    opacity: f32,
    background_color: u32,
    percent: f32,
    round_corners: f32,
    progress_width: f32,
    progress_height: f32,
    has_text: bool,
    swap_buffers: bool,
) -> RenderPlan {
    splash::render(
        opacity,
        background_color,
        percent,
        round_corners,
        progress_width,
        progress_height,
        has_text,
        swap_buffers,
    )
}

#[no_mangle]
pub extern "C" fn es_splash_extra_bucket(z_index: f32) -> Bucket {
    splash::extra_bucket(z_index)
}

/// Fills `order` with the indexes of `z_index` in the order of the splash: lower z-index first, ties keep their order.
///
/// # Safety
/// `z_index` points to `count` floats and `order` points to `count` size_t, or both are null when `count` is 0.
#[no_mangle]
pub unsafe extern "C" fn es_splash_sort_extras(
    z_index: *const f32,
    count: usize,
    order: *mut usize,
) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let z_index = unsafe { std::slice::from_raw_parts(z_index, count) };
    let sorted = splash::sorted_extras(z_index);
    // SAFETY: guaranteed by the caller
    let order = unsafe { std::slice::from_raw_parts_mut(order, count) };
    order.copy_from_slice(&sorted);
}

#[no_mangle]
pub extern "C" fn es_splash_bindings(has_bindable: bool, fullscreen: bool) -> bool {
    splash::bindings_enabled(has_bindable, fullscreen)
}

#[no_mangle]
pub extern "C" fn es_splash_keeps_resources(fullscreen: bool) -> bool {
    splash::keeps_resources(fullscreen)
}

#[no_mangle]
pub extern "C" fn es_splash_keep_kind(is_text: bool, is_image: bool, is_nine_patch: bool) -> u8 {
    splash::keep_kind(is_text, is_image, is_nine_patch)
}
