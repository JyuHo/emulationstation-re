//! The remaining rules of the pages of the interface: their rows, their texts, their places and what their buttons do.
//! C++ keeps the components, translates the texts and draws.

use crate::settings_page::Label;
use crate::text::Text;
use es_utils::key_editor::{self, EntryLayout, HelpAction, MouseRow, Rows as KeyRows};
use std::ffi::c_void;

/// Gives the tabs of the page of the keyboard mappings.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_tabs(
    is_editable: bool,
    player_2: bool,
    player_3: bool,
    player_4: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, label: Label, id: Text, is_first: bool),
) {
    for (place, tab) in key_editor::tabs(is_editable, [player_2, player_3, player_4])
        .into_iter()
        .enumerate()
    {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, tab.label.into(), tab.id.as_bytes().into(), place == 0) }
    }
}

#[no_mangle]
pub extern "C" fn es_key_entry_layout(
    text_height: f32,
    has_combinations: bool,
    window_width: f32,
) -> EntryLayout {
    key_editor::entry_layout(text_height, has_combinations, window_width)
}

#[no_mangle]
pub extern "C" fn es_key_page(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> key_editor::Page {
    key_editor::page(screen_width, screen_height, full_screen)
}

#[no_mangle]
pub extern "C" fn es_key_page_rows(
    screen_height: f32,
    size_height: f32,
    title_height: f32,
    subtitle_height: f32,
    has_tabs: bool,
    buttons_height: f32,
) -> KeyRows {
    key_editor::page_rows(
        screen_height,
        size_height,
        title_height,
        subtitle_height,
        has_tabs,
        buttons_height,
    )
}

#[no_mangle]
pub extern "C" fn es_key_mouse_row(is_editable: bool, stick: Text) -> MouseRow {
    // SAFETY: guaranteed by the caller
    key_editor::mouse_row(is_editable, unsafe { stick.get() })
}

/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_mouse_choices(
    stick: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, label: Label, value: Text, is_chosen: bool),
) {
    // SAFETY: guaranteed by the caller
    let stick = unsafe { stick.get() };
    for (choice, chosen) in key_editor::mouse_choices(stick) {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                out,
                choice.label.into(),
                choice.value.as_bytes().into(),
                chosen,
            )
        }
    }
}

#[no_mangle]
pub extern "C" fn es_key_mouse_text(stick: Text) -> Label {
    // SAFETY: guaranteed by the caller
    key_editor::mouse_text(unsafe { stick.get() }).into()
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_help_actions(
    has_selection: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, action: HelpAction),
) {
    for action in key_editor::help_actions(has_selection) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, action) }
    }
}

#[no_mangle]
pub extern "C" fn es_key_starts_combinations(
    buttons: usize,
    is_editable: bool,
    has_combinations: bool,
) -> bool {
    key_editor::starts_combinations(buttons, is_editable, has_combinations)
}
