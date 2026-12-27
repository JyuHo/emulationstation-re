//! Replacing files, for the launcher.

use crate::disk;
use crate::text::Text;
use es_utils::replace::{replace, Kind};
use std::ffi::{c_int, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// 0, or the `errno` of what failed.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_file_replace(path: Text, content: Text) -> c_int {
    const EIO: c_int = 5;
    // SAFETY: guaranteed by the caller
    let (path, content) = unsafe { (path.get(), content.get()) };
    let result = replace(Path::new(OsStr::from_bytes(path)), content, Kind::Usual);
    disk::forget(path);
    match result {
        Ok(()) => 0,
        Err(error) => error.raw_os_error().unwrap_or(EIO),
    }
}
