//! The files that come with a game on discs.

use crate::text::{sink, Append, Text};
use es_utils::disc_files;
use std::ffi::c_void;

/// Whether the files with this extension, in small letters, name others.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_disc_names_files(extension: Text) -> bool {
    // SAFETY: guaranteed by the caller
    disc_files::names_files(unsafe { extension.get() })
}

/// Gives each name to `add`, as it is written in the file of the game.
///
/// # Safety
/// The texts are valid, and `add` takes `out`.
#[no_mangle]
pub unsafe extern "C" fn es_disc_files(game: Text, contents: Text, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { disc_files::read(game.get(), contents.get(), sink(out, add)) };
}
