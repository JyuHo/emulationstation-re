//! The panel shown over a game, and the memory it tells.

use crate::text::{sink, Append};
use es_utils::memory::{self, Usage};
use es_utils::side_panel::{self, Content, Layout, Rect, RowPlace, SaveRowPlace};
use std::ffi::c_void;
use std::path::Path;

#[no_mangle]
pub extern "C" fn es_side_panel_layout(content: &Content) -> Layout {
    side_panel::layout(content)
}

#[no_mangle]
pub extern "C" fn es_memory_of_machine() -> Usage {
    memory::read_machine()
}

#[no_mangle]
pub extern "C" fn es_memory_of_cards() -> Usage {
    memory::read_cards(Path::new("/sys/class/drm"))
}

#[no_mangle]
pub extern "C" fn es_memory_of_nvidia() -> Usage {
    memory::read_nvidia()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_memory_text(usage: &Usage, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(usage.text().as_bytes()) };
}

#[no_mangle]
pub extern "C" fn es_side_panel_header_title(layout: &Layout) -> Rect {
    side_panel::header_title(layout)
}

#[no_mangle]
pub extern "C" fn es_side_panel_header_game(layout: &Layout) -> Rect {
    side_panel::header_game(layout)
}

#[no_mangle]
pub extern "C" fn es_side_panel_header_hint(layout: &Layout, screen_height: f32) -> Rect {
    side_panel::header_hint(layout, screen_height)
}

#[no_mangle]
pub extern "C" fn es_side_panel_empty_save(layout: &Layout) -> Rect {
    side_panel::empty_save(layout)
}

#[no_mangle]
pub extern "C" fn es_side_panel_main_row(
    layout: &Layout,
    at: i32,
    is_volume: bool,
    label_share: f32,
) -> RowPlace {
    side_panel::main_row(layout, at, is_volume, label_share)
}

#[no_mangle]
pub extern "C" fn es_side_panel_save_row(layout: &Layout, seen: i32) -> SaveRowPlace {
    side_panel::save_row(layout, seen)
}

#[no_mangle]
pub extern "C" fn es_side_panel_shortcut_button(layout: &Layout, seen: i32, button: usize) -> Rect {
    side_panel::shortcut_button(layout, seen, button)
}

#[no_mangle]
pub extern "C" fn es_side_panel_shortcut_label(layout: &Layout, seen: i32, buttons: usize) -> Rect {
    side_panel::shortcut_label(layout, seen, buttons)
}

#[no_mangle]
pub extern "C" fn es_side_panel_memory_row(layout: &Layout, y: f32) -> RowPlace {
    side_panel::memory_row(layout, y)
}
