//! The shortcuts in the folder of the games that open an installed emulator.

use crate::text::{sink, Append, Text, Texts};
use es_utils::emulator_shortcut::{self, Places};
use std::ffi::c_void;

#[repr(C)]
pub struct PlacesData {
    games: Text,
    configs: Text,
    saves: Text,
    cache: Text,
    bios: Text,
}

/// Writes the shortcut of an installed emulator. If it fails, `append` receives why.
///
/// # Safety
/// The texts are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_shortcut_install(
    id: Text,
    name: Text,
    command: Texts,
    places: &PlacesData,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let result = unsafe {
        let places = Places {
            games: places.games.get(),
            configs: places.configs.get(),
            saves: places.saves.get(),
            cache: places.cache.get(),
            bios: places.bios.get(),
        };
        let command = command.get();
        emulator_shortcut::install(id.get(), name.get(), &command, &places)
    };
    report(result, error, append)
}

/// Removes the shortcut of an emulator that ES uninstalls. If it fails, `append` receives why.
///
/// # Safety
/// The texts are valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_shortcut_remove(
    id: Text,
    games: Text,
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let result = unsafe { emulator_shortcut::remove(id.get(), games.get()) };
    report(result, error, append)
}

/// # Safety
/// `append` accepts `error`.
unsafe fn report(result: Result<(), String>, error: *mut c_void, append: Append) -> bool {
    if let Err(message) = &result {
        // SAFETY: guaranteed by the caller
        unsafe { sink(error, append)(message.as_bytes()) }
    }
    result.is_ok()
}
