//! What the buttons, the themes and the help bar do in the lists of the games.

use crate::text::{ByValue, Text};
use es_utils::list_actions::{self, Action, Button, Keys, Prompt, State};
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_named(name: Text) -> Action {
    // SAFETY: guaranteed by the caller
    list_actions::named(unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_game_list_pressed(state: &State, ByValue(button): ByValue<Button>) -> Action {
    state.pressed(button)
}

#[no_mangle]
pub extern "C" fn es_game_list_held(state: &State, ByValue(button): ByValue<Button>) -> Action {
    state.held(button)
}

#[no_mangle]
pub extern "C" fn es_game_list_moved(state: &State, keys: &Keys) -> Action {
    state.moved(keys)
}

/// Gives the help bar to `add`.
///
/// # Safety
/// `add` can be called with `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_list_prompts(
    state: &State,
    is_wide: bool,
    is_left: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, prompt: &Prompt),
) {
    for prompt in state.prompts(is_wide, is_left) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &prompt) };
    }
}
