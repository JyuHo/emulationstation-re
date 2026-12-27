//! The games of the NetPlay lobby.

use crate::text::{sink, Append, Text};
use es_utils::netplay_games;
use std::ffi::c_void;

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_core(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&netplay_games::core(name));
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_game_name(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&netplay_games::game_name(name));
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_is_game(name: Text, file: Text, wanted: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, file, wanted) = unsafe { (name.get(), file.get(), wanted.get()) };
    netplay_games::is_game(name, file, wanted)
}
