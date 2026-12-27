//! The lists of The Bezel Project.

use crate::text::{sink, Append, Text};
use es_utils::bezels;
use std::ffi::c_void;

/// A system of the list
#[repr(C)]
pub struct SystemData {
    name: Text,
    repository: Text,
    folder: Text,
    bezel: Text,
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_systems(
    list: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, system: &SystemData),
) {
    // SAFETY: guaranteed by the caller
    for system in bezels::systems(unsafe { list.get() }) {
        let data = SystemData {
            name: system.name.into(),
            repository: system.repository.into(),
            folder: system.folder.into(),
            bezel: system.bezel.into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) }
    }
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_index(
    list: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, md5: Text, file: Text),
) {
    // SAFETY: guaranteed by the caller
    for bezel in bezels::index(unsafe { list.get() }) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, bezel.md5.as_slice().into(), bezel.file.into()) }
    }
}

/// Gives what the file of a game and its picture have in common.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_key(file: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&bezels::key(file.get())) }
}

/// Gives a name for an address.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_escape(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(bezels::escape(name.get()).as_bytes()) }
}

/// Gives the address of a picture. An empty folder is for the one of the system: it gives nothing if ES cannot use it.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_address(
    repository: Text,
    folder: Text,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (repository, folder, file) = unsafe { (repository.get(), folder.get(), file.get()) };
    let folder = Some(folder).filter(|folder| !folder.is_empty());
    if folder.is_some() || bezels::is_picture(file) {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(&bezels::address(repository, folder, file)) }
    }
}

/// Whether a file in the folder of the games is not a game.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_is_ignored(file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    bezels::is_ignored(unsafe { file.get() })
}
