//! Where the files of the keyboard of a game are, and which setting value it takes.

use crate::text::{sink, Append, Text};
use es_utils::game_paths;
use std::ffi::c_void;

/// Gives the keyboard mapping file of a game.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_key_mapping_path(
    path: Text,
    is_directory: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&game_paths::key_mapping_path(path, is_directory)) }
}

/// Gives the `.p2k.cfg` file of a game.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_p2k_path(
    path: Text,
    is_directory: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&game_paths::p2k_path(path, is_directory)) }
}

/// The value of a setting for a game. The result points into one of the given texts.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_current_setting(game: Text, system: Text, global: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let (game, system, global) = unsafe { (game.get(), system.get(), global.get()) };
    game_paths::current_setting(game, system, global).into()
}
