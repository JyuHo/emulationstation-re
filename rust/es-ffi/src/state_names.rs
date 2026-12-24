//! The names of the saved states.

use crate::text::{sink, Append, Text};
use es_utils::state_names;
use std::ffi::c_void;

/// Gives the whole name, then what each part of the pattern is in it. Gives nothing if it does not have its form.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_name_read(
    pattern: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (pattern, name) = unsafe { (pattern.get(), name.get()) };
    let parts = state_names::read(pattern, name);
    // SAFETY: guaranteed by the caller
    let out = unsafe { sink(out, append) };
    let is_right = parts.is_some();
    parts.into_iter().flatten().for_each(out);
    is_right
}

/// Puts the name of a game in a pattern. `checksum` is the one that PCSX2 adds.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_name_game(
    pattern: Text,
    game: Text,
    checksum: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (pattern, game, checksum) = unsafe { (pattern.get(), game.get(), checksum.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&state_names::replace_game(pattern, game, checksum)) }
}

/// Puts a slot in a pattern. Less than 0 is the state that ES makes when the game ends.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_name_slot(
    pattern: Text,
    slot: i32,
    out: *mut c_void,
    append: Append,
) {
    let slot = (slot >= 0).then_some(slot);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&state_names::replace_slot(pattern.get(), slot)) }
}
