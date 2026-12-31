//! The games downloaded from a RomM server, kept in `downloaded.txt`.

use crate::text::Text;
use es_utils::os::OsStrExt;
use es_utils::romm_downloaded;
use std::ffi::OsStr;
use std::path::Path;

/// Records or forgets a game downloaded from the server.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_downloaded_record(
    file: Text,
    path: Text,
    downloaded: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, path) = unsafe { (file.get(), path.get()) };
    romm_downloaded::record(Path::new(OsStr::from_bytes(file)), path, downloaded)
}

/// Whether the server already gave this game.
///
/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_downloaded_has(file: Text, path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (file, path) = unsafe { (file.get(), path.get()) };
    romm_downloaded::has(Path::new(OsStr::from_bytes(file)), path)
}
