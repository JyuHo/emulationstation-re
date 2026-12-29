//! The keys and the mouse that ES gives to a game, on Windows. False when Windows refuses them.

use es_utils::windows_input;

#[no_mangle]
pub extern "C" fn es_input_key(code: i32, is_pressed: bool) -> bool {
    u16::try_from(code).is_ok_and(|code| windows_input::key(code, is_pressed))
}

#[no_mangle]
pub extern "C" fn es_input_button(code: i32, is_pressed: bool) -> bool {
    u16::try_from(code).is_ok_and(|code| windows_input::button(code, is_pressed))
}

#[no_mangle]
pub extern "C" fn es_input_move(x: i32, y: i32) -> bool {
    windows_input::move_mouse(x, y)
}
