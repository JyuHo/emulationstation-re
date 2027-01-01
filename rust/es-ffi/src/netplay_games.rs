//! The games of the NetPlay lobby.

use crate::text::{sink, Append, Text, Texts};
use es_utils::netplay_games;
use es_utils::netplay_lobby::Found;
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

/// Whether a system has a core: the known names are compared without case.
///
/// # Safety
/// The text and the names are valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_has_core(core: Text, known_names: Texts) -> bool {
    // SAFETY: guaranteed by the caller
    let core = unsafe { core.get() };
    // SAFETY: guaranteed by the caller
    let names = unsafe { known_names.get() };
    netplay_games::has_core(core, &names)
}

/// Whether a system can be searched for a game of the lobby.
#[no_mangle]
pub extern "C" fn es_netplay_searchable_system(
    is_netplay_supported: bool,
    requires_core: bool,
    has_core: bool,
) -> bool {
    netplay_games::searchable_system(is_netplay_supported, requires_core, has_core)
}

/// What this computer has for a game of the lobby.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_found(
    is_lan: bool,
    has_file: bool,
    crc: Text,
    file_crc: Text,
    lobby_core: Text,
    file_has_core: bool,
) -> Found {
    // SAFETY: guaranteed by the caller
    let (crc, file_crc, lobby_core) = unsafe { (crc.get(), file_crc.get(), lobby_core.get()) };
    netplay_games::found(is_lan, has_file, crc, file_crc, lobby_core, file_has_core)
}
