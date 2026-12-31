//! The synchronization with RomM.

use crate::text::{sink, Append, Text, Texts};
use es_utils::json::Json;
use es_utils::json_view::View;
use es_utils::romm;
use es_utils::romm_json;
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

#[repr(C)]
pub struct ServerPlatformData {
    id: i32,
    rom_count: i64,
    slug: Text,
    system: Text,
}

/// Gives the platforms of the server with the system of each. `config` is null when `/api/config` failed.
///
/// # Safety
/// `node` is in the document, `systems` is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_server_platforms(
    platforms: &Json,
    node: usize,
    config: *const Json,
    config_node: usize,
    systems: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, platform: &ServerPlatformData),
) {
    // SAFETY: guaranteed by the caller
    let systems = unsafe { systems.get() };
    let config = if config.is_null() {
        None
    } else {
        // SAFETY: guaranteed by the caller
        Some(View::at(unsafe { &*config }, config_node))
    };
    for platform in romm_platforms::server_platforms(View::at(platforms, node), config, &systems) {
        let data = ServerPlatformData {
            id: platform.id,
            rom_count: platform.rom_count,
            slug: platform.slug.as_slice().into(),
            system: platform.system.as_slice().into(),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &data) };
    }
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

/// The document of a JSON value, or nothing when the value has none.
///
/// # Safety
/// `json` is a document that lives during the call, or null.
unsafe fn document<'a>(json: *const Json) -> Option<&'a Json> {
    if json.is_null() {
        None
    } else {
        // SAFETY: guaranteed by the caller
        Some(unsafe { &*json })
    }
}

/// The text of a field of an answer.
///
/// # Safety
/// `json` is a document or null, the text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_str(
    json: *const Json,
    node: usize,
    key: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, mut out) = unsafe { (key.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    out(&romm_json::str(document, node, key));
}

/// A whole number of a field of an answer.
///
/// # Safety
/// `json` is a document or null and the text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_integer(
    json: *const Json,
    node: usize,
    key: Text,
    default: i64,
) -> i64 {
    // SAFETY: guaranteed by the caller
    let key = unsafe { key.get() };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    romm_json::integer(document, node, key, default)
}

/// The same for an `int`.
///
/// # Safety
/// `json` is a document or null and the text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_small_integer(
    json: *const Json,
    node: usize,
    key: Text,
    default: i32,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let key = unsafe { key.get() };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    romm_json::small_integer(document, node, key, default)
}

/// The number of a field of an answer.
///
/// # Safety
/// `json` is a document or null and the text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_number(
    json: *const Json,
    node: usize,
    key: Text,
    default: f64,
) -> f64 {
    // SAFETY: guaranteed by the caller
    let key = unsafe { key.get() };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    romm_json::number(document, node, key, default)
}

/// The truth of a boolean field of an answer.
///
/// # Safety
/// `json` is a document or null and the text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_boolean(
    json: *const Json,
    node: usize,
    key: Text,
    default: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let key = unsafe { key.get() };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    romm_json::boolean(document, node, key, default)
}

/// The texts of an array of an answer, joined.
///
/// # Safety
/// `json` is a document or null, the texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_join(
    json: *const Json,
    node: usize,
    key: Text,
    separator: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, separator, mut out) = unsafe { (key.get(), separator.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    out(&romm_json::join(document, node, key, separator));
}

/// The first text of an array of an answer.
///
/// # Safety
/// `json` is a document or null, the text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_json_first(
    json: *const Json,
    node: usize,
    key: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (key, mut out) = unsafe { (key.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let document = unsafe { document(json) };
    out(&romm_json::first(document, node, key));
}
