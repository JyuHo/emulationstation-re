//! What the themes can show of a game.

use crate::text::{sink, Append, Text};
use es_utils::game_properties::{extra_place, players, stars, Players};
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_extra_place(name: Text) -> usize {
    // SAFETY: guaranteed by the caller
    extra_place(unsafe { name.get() })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_stars(rating: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    stars(unsafe { rating.get() })
}

/// Returns how many can play, or gives a text and returns 0.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_players(text: Text, out: *mut c_void, append: Append) -> i32 {
    // SAFETY: guaranteed by the caller
    match players(unsafe { text.get() }) {
        Players::Count(count) => count,
        Players::Text(part) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(part) };
            0
        }
    }
}
