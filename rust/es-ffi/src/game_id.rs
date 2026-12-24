//! The identifiers of games in the names of their saved states.

use crate::text::{sink, Append, Text};
use es_utils::game_id;
use es_utils::nintendo64::Library;
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// # Safety
/// The text is valid during `'a`.
unsafe fn path<'a>(path: Text) -> &'a Path {
    // SAFETY: guaranteed by the caller
    Path::new(OsStr::from_bytes(unsafe { path.get() }))
}

/// Gives nothing when the game has no identifier. `kind` is an `EsGameId`.
///
/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_id(kind: i32, file: Text, out: *mut c_void, append: Append) {
    let read = match kind {
        0 => game_id::dolphin,
        1 => game_id::playstation,
        2 => game_id::playstation2,
        3 => game_id::psp,
        4 => game_id::nintendo_3ds,
        _ => return,
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&read(path(file))) }
}

#[no_mangle]
pub extern "C" fn es_n64_open() -> *mut Library {
    Box::into_raw(Box::default())
}

/// # Safety
/// `library` comes from `es_n64_open` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_n64_close(library: *mut Library) {
    if !library.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(library) });
    }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_n64_set_folder(library: &mut Library, folder: Text) {
    // SAFETY: guaranteed by the caller
    library.set_folder(unsafe { path(folder) });
}

/// Gives nothing when the file is not a cartridge. `kind` is an `EsN64Name`.
///
/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_n64_name(
    library: &mut Library,
    kind: i32,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (names, mut out) = unsafe { (library.names(path(file)), sink(out, append)) };
    match kind {
        0 => out(&names.header),
        1 => out(&names.good),
        2 => out(&names.state_prefix()),
        _ => {}
    }
}
