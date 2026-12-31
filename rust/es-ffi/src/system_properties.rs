//! The texts that a system shows for its play time and its number of games.

use crate::text::{sink, Append};
use es_utils::system_properties;
use std::ffi::c_void;

/// Gives the play time of a system as a text.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_game_time_text(seconds: i64, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&system_properties::game_time_text(seconds)) }
}

/// Gives the visible and total number of games when they differ. False when they are equal, with nothing written.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_total_text(
    total: i32,
    visible: i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    let text = system_properties::total_text(total, visible);
    if let Some(text) = &text {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(text) }
    }
    text.is_some()
}
