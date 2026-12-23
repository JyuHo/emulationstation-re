//! The titles of music files.

use crate::text::{sink, Append, Text};
use es_utils::song;
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_song_title(file: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (file.get(), sink(out, append)) };
    out(&song::title(Path::new(OsStr::from_bytes(path))));
}
