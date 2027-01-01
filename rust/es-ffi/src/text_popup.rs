//! The text input popup and its keyboard on the screen.

use es_utils::component::Pair;
use es_utils::menu_layout::Screen;
use es_utils::text_popup::{
    self, Finish, HelpPrompt, KeyboardAction, KeyboardInput, NavPress, Navigation, OskKeyboard,
    OskLayout, PopupLayout, PopupResize,
};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_text_popup_layout(
    screen: Screen,
    title_height: f32,
    line_height: f32,
    buttons_height: f32,
    is_multi_line: bool,
) -> PopupLayout {
    text_popup::popup_layout(
        screen,
        title_height,
        line_height,
        buttons_height,
        is_multi_line,
    )
}

#[no_mangle]
pub extern "C" fn es_text_popup_resize(
    width: f32,
    height: f32,
    title_height: f32,
    buttons_height: f32,
) -> PopupResize {
    text_popup::popup_resize(width, height, title_height, buttons_height)
}

#[no_mangle]
pub extern "C" fn es_text_popup_closes_on_back(is_back: bool, value: i32) -> bool {
    text_popup::closes_on_back(is_back, value)
}

#[no_mangle]
pub extern "C" fn es_text_popup_osk_layout(
    screen_width: i32,
    window_width: f32,
    title_height: f32,
    text_height: f32,
) -> OskLayout {
    text_popup::osk_layout(screen_width, window_width, title_height, text_height)
}

#[no_mangle]
pub extern "C" fn es_text_popup_osk_keyboard(
    screen_width: i32,
    window_width: f32,
    keyboard_height: f32,
    keyboard_y: f32,
) -> OskKeyboard {
    text_popup::osk_keyboard(screen_width, window_width, keyboard_height, keyboard_y)
}

#[no_mangle]
pub extern "C" fn es_text_popup_keyboard_input(press: KeyboardInput) -> KeyboardAction {
    text_popup::keyboard_input(press)
}

#[no_mangle]
pub extern "C" fn es_text_popup_navigate(press: NavPress) -> Navigation {
    text_popup::navigate(press)
}

#[no_mangle]
pub extern "C" fn es_text_popup_finish(screen: Screen, size: &Pair, is_multi_line: bool) -> Finish {
    text_popup::finish(screen, *size, is_multi_line)
}

/// Gives the prompts that a popup adds to those of its grid.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_popup_help_prompts(
    is_keyboard: bool,
    has_ok: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, prompt: HelpPrompt),
) {
    for prompt in text_popup::help_prompts(is_keyboard, has_ok) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, prompt) };
    }
}
