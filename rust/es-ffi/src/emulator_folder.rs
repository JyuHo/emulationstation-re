//! The folders of the emulators that ES installs.

use crate::text::Text;
use es_utils::emulator_folder;
use es_utils::os::OsStrExt;
use std::ffi::OsStr;
use std::path::Path;

/// # Safety
/// The text is valid as long as the path is used.
unsafe fn path<'a>(text: Text) -> &'a Path {
    // SAFETY: guaranteed by the caller
    Path::new(OsStr::from_bytes(unsafe { text.get() }))
}

/// Prepares what was extracted in this folder. `mark` makes the emulator portable, if it is not empty.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_folder_prepare(folder: Text, mark: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (folder, mark) = unsafe { (path(folder), mark.get()) };
    emulator_folder::prepare(folder, mark).is_ok()
}

/// Puts a prepared folder in the place of the one of the emulator, whose settings are kept.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_folder_replace(
    folder: Text,
    prepared: Text,
    is_known: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (folder, prepared) = unsafe { (path(folder), path(prepared)) };
    emulator_folder::replace(folder, prepared, is_known).is_ok()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_folder_has_own_files(folder: Text) -> bool {
    // SAFETY: guaranteed by the caller
    emulator_folder::has_own_files(unsafe { path(folder) })
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_folder_uninstall(folder: Text, keeps_own: bool) -> bool {
    // SAFETY: guaranteed by the caller
    emulator_folder::uninstall(unsafe { path(folder) }, keeps_own).is_ok()
}

/// Whether the program needs the libraries of Visual C++, that this Windows does not have.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_lacks_visual_cpp(program: Text) -> bool {
    // SAFETY: guaranteed by the caller
    emulator_folder::lacks_visual_cpp(unsafe { path(program) })
}
