//! The CRC32 and the MD5 of the games.

use crate::text::{sink, Append, Text};
use es_utils::game_hashes::{crc32, is_known, md5, seven_zip};
use std::ffi::c_void;

/// Gives the CRC32 of a game, or of the only file of its archive. Nothing if it cannot be read.
///
/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_crc32(
    game: Text,
    in_archive: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    if let Some(crc) = crc32(unsafe { game.get() }, in_archive) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(crc.as_bytes()) };
    }
}

/// The same with the MD5.
///
/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_game_md5(
    game: Text,
    in_archive: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    if let Some(md5) = md5(unsafe { game.get() }, in_archive) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(md5.as_bytes()) };
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_is_known_md5(md5: Text) -> bool {
    // SAFETY: guaranteed by the caller
    is_known(unsafe { md5.get() })
}

/// Gives the name of the program of 7-Zip.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_seven_zip(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(seven_zip().as_bytes()) };
}
