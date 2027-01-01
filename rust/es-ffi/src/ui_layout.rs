//! The layout of the dialogs and the small shared rules of the interface.

use crate::text::{sink, Append, Text};
use es_utils::ui_layout::{self, EcoMode, FileBrowserLayout, Placement, Slide};
use std::ffi::c_void;

/// The width of the wide dialogs.
#[no_mangle]
pub extern "C" fn es_ui_wide_dialog_width(screen_width: f32, screen_height: f32) -> f32 {
    ui_layout::wide_dialog_width(screen_width, screen_height)
}

/// The size and place of a wide dialog. `height_ratio` is the part of the height it takes.
#[no_mangle]
pub extern "C" fn es_ui_wide_dialog_placement(
    screen_width: f32,
    screen_height: f32,
    height_ratio: f32,
    full_screen: bool,
) -> Placement {
    ui_layout::wide_dialog_placement(screen_width, screen_height, height_ratio, full_screen)
}

/// The place of a menu, in the middle of the screen or 0.15 from the top.
#[no_mangle]
pub extern "C" fn es_ui_menu_placement(
    screen_width: f32,
    screen_height: f32,
    width: f32,
    height: f32,
    full_screen: bool,
) -> Placement {
    ui_layout::menu_placement(screen_width, screen_height, width, height, full_screen)
}

/// The positions of the animation of a settings menu.
#[no_mangle]
pub extern "C" fn es_ui_menu_slide(
    screen_width: f32,
    screen_height: f32,
    width: f32,
    height: f32,
    full_screen: bool,
) -> Slide {
    ui_layout::menu_slide(screen_width, screen_height, width, height, full_screen)
}

/// The size and place of the file browser.
#[no_mangle]
pub extern "C" fn es_ui_file_browser_layout(
    screen_width: f32,
    screen_height: f32,
    width: f32,
    full_screen: bool,
) -> FileBrowserLayout {
    ui_layout::file_browser_layout(screen_width, screen_height, width, full_screen)
}

/// The size and place of the metadata editor.
#[no_mangle]
pub extern "C" fn es_ui_meta_data_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> Placement {
    ui_layout::meta_data_placement(screen_width, screen_height, full_screen)
}

/// The text shown in a text row, masked when it is a password with a value.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ui_input_text_shown(
    value: Text,
    password: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let value = unsafe { value.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(ui_layout::input_text_shown(value, password)) }
}

/// The text shown after an edit of a text row: a password is always masked.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ui_input_text_edited(
    value: Text,
    password: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let value = unsafe { value.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(ui_layout::input_text_edited(value, password)) }
}

/// The text whose width is measured: two spaces are added.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ui_input_text_sized(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    let sized = ui_layout::input_text_sized(text);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&sized) }
}

/// The frame limit and the video previews that follow the eco mode.
#[no_mangle]
pub extern "C" fn es_ui_eco_mode(is_eco: bool) -> EcoMode {
    ui_layout::eco_mode(is_eco)
}

/// Whether an address is not the sentinel of a computer without a network.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_connected(ip: Text) -> bool {
    // SAFETY: guaranteed by the caller
    ui_layout::connected(unsafe { ip.get() })
}
