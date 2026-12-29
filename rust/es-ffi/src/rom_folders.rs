//! The standard folders of the ROMs folder.

use crate::text::{sink, Append, Text};
use std::ffi::c_void;

/// Gives the paths of the folders of the list file that could not be created. The other missing folders
/// were created; existing ones are left as they are.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_rom_folders_create(
    roms_folder: Text,
    list_file: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (roms_folder, list_file) = unsafe { (roms_folder.get(), list_file.get()) };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for path in es_utils::rom_folders::create_from_file(roms_folder, list_file) {
        add(&path);
    }
}
