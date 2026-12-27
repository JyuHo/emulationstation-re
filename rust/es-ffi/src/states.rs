//! The saved states of the games.

use crate::list::List;
use crate::text::Text;
use es_utils::states::{next_slot, renumber, Patterns, State};
use std::ffi::c_void;

/// `EsStatePatterns` of `es_rust.h`.
#[repr(C)]
pub struct PatternsData {
    file: Text,
    image: Text,
    autosave_file: Text,
    autosave_image: Text,
    rom_group: i32,
    slot_group: i32,
    extra_group: i32,
}

/// `EsState` of `es_rust.h`.
#[repr(C)]
pub struct StateData {
    game: Text,
    extra: Text,
    slot: i32,
    file_pattern: Text,
    image_pattern: Text,
    image: Text,
}

/// Gives to `set` what the name of a file tells. False if it is not the one of a state.
///
/// # Safety
/// The texts are valid, and `set` accepts `out` and copies the texts it keeps.
#[no_mangle]
pub unsafe extern "C" fn es_state_read(
    patterns: &PatternsData,
    name: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, state: &StateData),
) -> bool {
    // SAFETY: guaranteed by the caller
    let (patterns, name) = unsafe {
        let patterns = Patterns {
            file: patterns.file.get(),
            image: patterns.image.get(),
            autosave_file: patterns.autosave_file.get(),
            autosave_image: patterns.autosave_image.get(),
            rom_group: patterns.rom_group,
            slot_group: patterns.slot_group,
            extra_group: patterns.extra_group,
        };
        (patterns, name.get())
    };
    let Some(state) = State::read(&patterns, name) else {
        return false;
    };
    let data = StateData {
        game: state.game.into(),
        extra: state.extra.into(),
        slot: state.slot.unwrap_or(-1),
        file_pattern: state.file_pattern[..].into(),
        image_pattern: state.image_pattern[..].into(),
        image: state.image[..].into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) }
    true
}

/// The slot after the last one, or -99 if there are only automatic states.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_next_slot(slots: List<i32>, first: i32) -> i32 {
    // SAFETY: guaranteed by the caller
    next_slot(unsafe { slots.get() }, first).unwrap_or(-99)
}

/// Gives the place in the list and the new slot of each state to move, in the order to do it.
///
/// # Safety
/// The list is valid, and `change` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_renumber(
    slots: List<i32>,
    first: i32,
    out: *mut c_void,
    change: unsafe extern "C" fn(out: *mut c_void, state: usize, slot: i32),
) {
    // SAFETY: guaranteed by the caller
    for (state, slot) in renumber(unsafe { slots.get() }, first) {
        // SAFETY: guaranteed by the caller
        unsafe { change(out, state, slot) }
    }
}
