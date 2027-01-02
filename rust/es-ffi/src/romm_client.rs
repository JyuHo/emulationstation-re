//! The client of a `RomM` server.

use crate::text::{sink, Append, Text};
use es_utils::romm_client::{self as client, Look, Watch};
use es_utils::romm_page::Answer;
use std::ffi::c_void;

/// The address of a page of a server.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_address(
    server: Text,
    path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (server, path, mut out) = unsafe { (server.get(), path.get(), sink(out, append)) };
    out(&client::address(server, path));
}

/// A field of a `multipart/form-data` request.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_form_field(
    boundary: Text,
    name: Text,
    value: Text,
    content_type: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (boundary, name, mut out) = unsafe { (boundary.get(), name.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let (value, content_type) = unsafe { (value.get(), content_type.get()) };
    out(&client::form_field(boundary, name, value, content_type));
}

/// A file of a `multipart/form-data` request.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_form_file(
    boundary: Text,
    name: Text,
    file: Text,
    content: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (boundary, name, mut out) = unsafe { (boundary.get(), name.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let (file, content) = unsafe { (file.get(), content.get()) };
    out(&client::form_file(boundary, name, file, content));
}

/// `limit`: in seconds, without a new byte if `is_stall`. The times are in milliseconds.
#[no_mangle]
pub extern "C" fn es_romm_watch(now: i64, limit: i32, is_stall: bool) -> Watch {
    Watch::new(now, limit, is_stall)
}

#[no_mangle]
pub extern "C" fn es_romm_look(watch: &mut Watch, now: i64, position: i64) -> Look {
    watch.look(now, position)
}

/// What the server says of an error.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_error(status: i32, body: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (body, mut out) = unsafe { (body.get(), sink(out, append)) };
    out(&client::error(status, body));
}

/// Gives the version of the server, and says whether it can pair a device from its own page.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_version(body: Text, out: *mut c_void, append: Append) -> bool {
    // SAFETY: guaranteed by the caller
    let (body, mut out) = unsafe { (body.get(), sink(out, append)) };
    let (version, can_pair) = client::version(body);
    out(&version);
    can_pair
}

/// Asks to pair a device. `version`: the one of ES.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_pairing_request(
    device: Text,
    name: Text,
    version: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (device, name, mut out) = unsafe { (device.get(), name.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    out(&client::pairing_request(device, name, unsafe {
        version.get()
    }));
}

/// The request that asks the state of a device pairing.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_device_token_request(
    device_code: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (device_code, mut out) = unsafe { (device_code.get(), sink(out, append)) };
    out(&client::device_token_request(device_code));
}

/// The request that exchanges a pairing code.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_code_exchange_request(
    code: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (code, mut out) = unsafe { (code.get(), sink(out, append)) };
    out(&client::code_exchange_request(code));
}

#[repr(C)]
pub struct Invitation {
    device_code: Text,
    user_code: Text,
    page: Text,
    address: Text,
    interval: i32,
    expires_in: i32,
}

impl Invitation {
    /// The result is valid as long as `found`.
    pub(crate) fn new(found: &client::Invitation) -> Self {
        Invitation {
            device_code: found.device_code[..].into(),
            user_code: found.user_code[..].into(),
            page: found.page[..].into(),
            address: found.address[..].into(),
            interval: found.interval,
            expires_in: found.expires_in,
        }
    }
}

/// Reads the answer to `es_romm_pairing_request`. False if it cannot be read; a code that is missing is empty.
///
/// # Safety
/// The texts are valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_invitation(
    server: Text,
    body: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &Invitation),
) -> bool {
    // SAFETY: guaranteed by the caller
    let found = unsafe { client::invitation(server.get(), body.get()) };
    if let Some(found) = &found {
        // SAFETY: guaranteed by the caller
        unsafe { set(out, &Invitation::new(found)) };
    }
    found.is_some()
}

#[repr(C)]
pub struct Token {
    token: Text,
    expires_at: Text,
    device: Text,
    scopes: Text,
}

/// Reads what lets a device use the server. `is_exchanged`: for a code typed by the player. False if there is none.
///
/// # Safety
/// The text is valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_token(
    body: Text,
    is_exchanged: bool,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &Token),
) -> bool {
    let name = if is_exchanged {
        "raw_token"
    } else {
        "access_token"
    };
    // SAFETY: guaranteed by the caller
    let found = client::token(unsafe { body.get() }, name);
    if let Some(found) = &found {
        let token = Token {
            token: found.token[..].into(),
            expires_at: found.expires_at[..].into(),
            device: found.device[..].into(),
            scopes: found.scopes[..].into(),
        };
        // SAFETY: guaranteed by the caller
        unsafe { set(out, &token) };
    }
    found.is_some()
}

/// What a refusal says while the player has not accepted the device. `detail`: what `es_romm_error` gives.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_refusal(status: i32, detail: Text) -> Answer {
    // SAFETY: guaranteed by the caller
    client::refusal(status, unsafe { detail.get() })
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_user_name(body: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (body, mut out) = unsafe { (body.get(), sink(out, append)) };
    out(&client::user_name(body));
}

/// What a failed exchange of a pairing code says.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_exchange_error(
    status: i32,
    detail: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (detail, mut out) = unsafe { (detail.get(), sink(out, append)) };
    out(&client::exchange_error(status, detail));
}
