//! The requests of the saves and of the medias of a RomM server.

use crate::text::{sink, Append, Text};
use es_utils::romm_download;
use std::ffi::c_void;

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_content_request(
    save: i64,
    device: Text,
    session: i64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (device, mut out) = unsafe { (device.get(), sink(out, append)) };
    out(&romm_download::save_content_request(save, device, session));
}

/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_save_upload_request(
    rom: i32,
    emulator: Text,
    slot: Text,
    hash: Text,
    device: Text,
    session: i64,
    overwrite: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (emulator, slot, hash, device) =
        unsafe { (emulator.get(), slot.get(), hash.get(), device.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::save_upload_request(
        rom, emulator, slot, hash, device, session, overwrite,
    ));
}

/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_path(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm_download::media_path(url));
}
