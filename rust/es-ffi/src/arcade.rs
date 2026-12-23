//! The names and the controls of arcade games.

use crate::text::{sink, Append, Text};
use es_utils::arcade::Arcade;
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// Reads both files. An empty path is not read. `error` receives the path of a file that is not right, then
/// what is wrong with it.
///
/// # Safety
/// The paths are valid, and `error` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_open(
    roms: Text,
    games: Text,
    out: *mut c_void,
    error: unsafe extern "C" fn(out: *mut c_void, file: Text, error: Text),
) -> *mut Arcade {
    let mut arcade = Arcade::default();
    let mut read = |file: Text, read: fn(&mut Arcade, &Path) -> Result<(), String>| {
        // SAFETY: guaranteed by the caller
        let path = unsafe { file.get() };
        if path.is_empty() {
            return;
        }
        if let Err(text) = read(&mut arcade, Path::new(OsStr::from_bytes(path))) {
            // SAFETY: guaranteed by the caller; `error` copies the texts
            unsafe { error(out, file, text.as_bytes().into()) }
        }
    };
    read(roms, Arcade::read_roms);
    read(games, Arcade::read_games);
    Box::into_raw(Box::new(arcade))
}

/// # Safety
/// `arcade` comes from `es_arcade_open` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_close(arcade: *mut Arcade) {
    if !arcade.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(arcade) });
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_name(
    arcade: &Arcade,
    rom: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(arcade.name(rom.get())) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_clone_of(
    arcade: &Arcade,
    rom: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(arcade.clone_of(rom.get())) }
}

/// Whether a rom has one of the flags.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_has(arcade: &Arcade, rom: Text, flags: u8) -> bool {
    // SAFETY: guaranteed by the caller
    arcade.has(unsafe { rom.get() }, flags).unwrap_or(false)
}

/// Whether a game has a flag, as a rom if it is one, then as a game of the system.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_game_has(
    arcade: &Arcade,
    name: Text,
    system: Text,
    is_arcade: bool,
    flag: u8,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, system) = unsafe { (name.get(), system.get()) };
    let rom = is_arcade.then(|| arcade.has(name, flag)).flatten();
    rom.unwrap_or_else(|| arcade.game_has(name, system, flag))
}
