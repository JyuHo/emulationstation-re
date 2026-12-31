//! The requests and files of the downloads of a RomM server.

use crate::text::{sink, Append, Text, Texts};
use es_utils::romm_download;
use std::ffi::c_void;

/// # Safety
/// The paths are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_content_request(
    rom: i32,
    file: Text,
    file_id: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (file, mut out) = unsafe { (file.get(), sink(out, append)) };
    out(&romm_download::content_request(rom, file, file_id));
}

/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_firmware_request(
    id: i32,
    file_name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (file_name, mut out) = unsafe { (file_name.get(), sink(out, append)) };
    out(&romm_download::firmware_request(id, file_name));
}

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
/// `ids` has `count` items and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_stored_media_request(
    ids: *const i32,
    count: usize,
    out: *mut c_void,
    append: Append,
) {
    let ids = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(ids, count) }
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::stored_media_request(ids));
}

/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_path(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm_download::media_path(url));
}

/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_playlist_entries(
    text: Text,
    folder: Text,
    own_playlist: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, entry: Text),
) {
    // SAFETY: guaranteed by the caller
    let (text, folder, own) = unsafe { (text.get(), folder.get(), own_playlist.get()) };
    for entry in romm_download::playlist_entries(text, folder, own) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, entry.as_slice().into()) };
    }
}

/// # Safety
/// The list is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_playlist_text(entries: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let entries = unsafe { entries.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::playlist_text(&entries));
}

/// The request that reads one page of a platform's games.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_library_page_request(
    platform: i32,
    limit: i32,
    offset: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::library_page_request(
        platform, limit, offset,
    ));
}

/// Where Batocera's Switch emulators look for updates and DLC.
///
/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_switch_update_dir(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (path.get(), sink(out, append)) };
    out(&romm_download::switch_update_dir(path));
}

/// The target of a media with its own suffix.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_suffix_name(
    target: Text,
    suffix: Text,
    extension: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (target, suffix, extension) = unsafe { (target.get(), suffix.get(), extension.get()) };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_download::media_suffix_name(target, suffix, extension));
}
