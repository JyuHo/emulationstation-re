//! The synchronization with RomM.

use crate::text::{sink, Append, Text, Texts};
use es_utils::romm;
use es_utils::romm_platforms;
use std::ffi::c_void;

/// Gives the address of a server, complete and without `/` at the end.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_server(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm::server(url));
}

/// Gives the path of a picture on the server, or nothing if it is elsewhere.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_resource(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    if let Some(path) = romm::resource(url) {
        out(&path);
    }
}

/// The part of the address that the list of the stored files has.
///
/// # Safety
/// The text is valid. The result is a part of it.
#[no_mangle]
pub unsafe extern "C" fn es_romm_resource_key(url: Text) -> Text {
    // SAFETY: guaranteed by the caller
    romm::resource_key(unsafe { url.get() }).into()
}

/// Gives a text ready for a request in JSON.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_escape(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (text, out) = unsafe { (text.get(), sink(out, append)) };
    romm::escape(text, out);
}

/// The seconds since 1970 of a date, or -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_seconds(date: Text) -> i64 {
    // SAFETY: guaranteed by the caller
    romm::seconds(unsafe { date.get() }).unwrap_or(-1)
}

/// Gives the system of a platform among `systems`, or nothing. `binding` is the platform that the server gives to the
/// folder, or an empty text.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_system(
    platform: Text,
    folder: Text,
    binding: Text,
    systems: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (platform, folder, binding) = unsafe { (platform.get(), folder.get(), binding.get()) };
    // SAFETY: guaranteed by the caller
    let (systems, mut out) = unsafe { (systems.get(), sink(out, append)) };
    let has_system = |system: &[u8]| systems.contains(&system);
    if let Some(system) = romm_platforms::system(platform, folder, binding, has_system) {
        out(&system);
    }
}
