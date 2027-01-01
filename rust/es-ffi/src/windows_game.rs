//! The running game, on Windows.

use crate::text::{sink, Append, Text};
use es_launch::launch::path;
use es_utils::windows_game::Game;
use std::ffi::c_void;

/// Runs the line. Null, with the reason, when it cannot.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`. The game is given back to `es_game_free`.
#[no_mangle]
pub unsafe extern "C" fn es_game_start(
    line: Text,
    output: Text,
    errors: Text,
    waits_for_all: bool,
    out: *mut c_void,
    add: Append,
) -> *mut Game {
    // SAFETY: guaranteed by the caller
    let (line, logs, mut add) = unsafe {
        let logs = [path(output.get()), path(errors.get())];
        (line.get(), logs, sink(out, add))
    };
    match Game::start(line, logs, waits_for_all) {
        Ok(game) => Box::into_raw(Box::new(game)),
        Err(error) => {
            add(error.to_string().as_bytes());
            std::ptr::null_mut()
        }
    }
}

/// # Safety
/// The game comes from `es_game_start`.
#[no_mangle]
pub unsafe extern "C" fn es_game_wait(game: *mut Game, milliseconds: u32) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { (*game).wait(milliseconds) }
}

/// # Safety
/// The game comes from `es_game_start`.
#[no_mangle]
pub unsafe extern "C" fn es_game_close(game: *mut Game) {
    // SAFETY: guaranteed by the caller
    unsafe { (*game).close() }
}

/// # Safety
/// The game comes from `es_game_start`.
#[no_mangle]
pub unsafe extern "C" fn es_game_pause(game: *mut Game, is_paused: bool) {
    // SAFETY: guaranteed by the caller
    unsafe { (*game).pause(is_paused) }
}

/// # Safety
/// The game comes from `es_game_start`.
#[no_mangle]
pub unsafe extern "C" fn es_game_code(game: *mut Game) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { (*game).code() }
}

/// Its programs go on if they are still there.
///
/// # Safety
/// The game comes from `es_game_start`, and is not used any more. Null does nothing.
#[no_mangle]
pub unsafe extern "C" fn es_game_free(game: *mut Game) {
    if game.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    drop(unsafe { Box::from_raw(game) });
}

#[no_mangle]
pub extern "C" fn es_game_is_in_front() -> bool {
    es_utils::windows_game::is_in_front()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn null_is_ignored() {
        // SAFETY: null is accepted
        unsafe { es_game_free(std::ptr::null_mut()) };
    }
}
