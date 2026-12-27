//! The BIOS files that the emulators miss.

use crate::text::{sink, Append, Text, Texts};
use es_utils::missing_bios::{self as bios, Missing};
use std::ffi::c_void;

#[repr(C)]
pub struct File {
    status: Text,
    md5: Text,
    path: Text,
}

impl From<&Missing> for File {
    fn from(file: &Missing) -> Self {
        Self {
            status: file.status.as_slice().into(),
            md5: file.md5.as_slice().into(),
            path: file.path.as_slice().into(),
        }
    }
}

/// Reads the answer of `batocera-systems`: gives each system, then its files.
///
/// # Safety
/// The texts are valid, and the functions accept `context`. They only use what they get before they return.
#[no_mangle]
pub unsafe extern "C" fn es_missing_bios(
    lines: Texts,
    context: *mut c_void,
    add_system: unsafe extern "C" fn(*mut c_void, name: Text),
    add_file: unsafe extern "C" fn(*mut c_void, file: &File),
) {
    // SAFETY: guaranteed by the caller
    let lines = unsafe { lines.get() };
    for system in bios::read(&lines) {
        // SAFETY: guaranteed by the caller
        unsafe { add_system(context, system.name.as_slice().into()) };
        for file in &system.files {
            // SAFETY: guaranteed by the caller
            unsafe { add_file(context, &file.into()) };
        }
    }
}

/// What follows the status of a file.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_missing_bios_sum(md5: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (md5, mut out) = unsafe { (md5.get(), sink(out, append)) };
    out(&bios::after_status(md5));
}
