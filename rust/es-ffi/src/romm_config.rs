//! The rules of the RomM settings.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::romm_config;
use es_utils::romm_medias::{Media, MEDIAS};
use std::ffi::c_void;

fn media_from(index: u8) -> Option<Media> {
    MEDIAS
        .iter()
        .map(|info| info.media)
        .find(|media| *media as u8 == index)
}

/// The index of the media chosen as image, or -1 when automatic.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_image_media(image: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    romm_config::image_media(unsafe { image.get() }).map_or(-1, |media| media as i32)
}

/// # Safety
/// The text and the list are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_fetches_from_library(image: Text, media: u8, keys: Texts) -> bool {
    // SAFETY: guaranteed by the caller
    let (image, keys) = unsafe { (image.get(), keys.get()) };
    media_from(media).is_some_and(|media| romm_config::fetches_from_library(image, media, &keys))
}

/// # Safety
/// The texts and the lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_fetches_with_rom(
    image: Text,
    media: u8,
    sync_keys: Texts,
    with_rom_keys: Texts,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (image, sync_keys, with_rom_keys) =
        unsafe { (image.get(), sync_keys.get(), with_rom_keys.get()) };
    media_from(media).is_some_and(|media| {
        romm_config::fetches_with_rom(image, media, &sync_keys, &with_rom_keys)
    })
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_has_scope(scopes: Text, scope: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (scopes, scope) = unsafe { (scopes.get(), scope.get()) };
    romm_config::has_scope(scopes, scope)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_is_paired(token: Text, paired_url: Text, base_url: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (token, paired_url, base_url) = unsafe { (token.get(), paired_url.get(), base_url.get()) };
    romm_config::is_paired(token, paired_url, base_url)
}

/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_server_cache_name(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm_config::server_cache_name(url));
}

/// # Safety
/// The list is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_join_list(items: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (items, mut out) = unsafe { (items.get(), sink(out, append)) };
    out(&romm_config::join_list(&items));
}

/// Gives the non-empty names of a comma-separated list, trimmed, in order.
///
/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_trimmed_list(settings: Text, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    let (settings, mut out) = unsafe { (settings.get(), sink(out, add)) };
    for name in romm_config::trimmed_list(settings) {
        out(&name);
    }
}

#[repr(C)]
pub struct CredentialsData {
    server: Text,
    token: Text,
    token_expires_at: Text,
    username: Text,
    device_id: Text,
    client_device_id: Text,
    scopes: Text,
}

/// Reads `credentials.json` and gives its fields to `set`. False if it is not a JSON object.
///
/// # Safety
/// The text is valid and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_credentials_read(
    text: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, credentials: &CredentialsData),
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(credentials) = romm_config::credentials(unsafe { text.get() }) else {
        return false;
    };
    let data = CredentialsData {
        server: credentials.server.as_slice().into(),
        token: credentials.token.as_slice().into(),
        token_expires_at: credentials.token_expires_at.as_slice().into(),
        username: credentials.username.as_slice().into(),
        device_id: credentials.device_id.as_slice().into(),
        client_device_id: credentials.client_device_id.as_slice().into(),
        scopes: credentials.scopes.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller; `set` copies the texts
    unsafe { set(out, &data) };
    true
}

/// Writes the JSON of `credentials.json`.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_credentials_write(
    server: Text,
    token: Text,
    token_expires_at: Text,
    username: Text,
    device_id: Text,
    client_device_id: Text,
    scopes: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (server, token, token_expires_at, username, device_id, client_device_id, scopes) = unsafe {
        (
            server.get(),
            token.get(),
            token_expires_at.get(),
            username.get(),
            device_id.get(),
            client_device_id.get(),
            scopes.get(),
        )
    };
    let credentials = romm_config::Credentials {
        server: server.to_vec(),
        token: token.to_vec(),
        token_expires_at: token_expires_at.to_vec(),
        username: username.to_vec(),
        device_id: device_id.to_vec(),
        client_device_id: client_device_id.to_vec(),
        scopes: scopes.to_vec(),
    };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&romm_config::credentials_json(&credentials));
}

#[repr(C)]
pub struct SettingsHost {
    get: unsafe extern "C" fn(Text, *mut c_void, Append),
    get_bool: unsafe extern "C" fn(Text) -> bool,
}

/// Gives each media setting: `withRom` is false for the media synced from the library, true for
/// those fetched with a rom.
///
/// # Safety
/// The host is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_config_media(
    host: &SettingsHost,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, with_rom: bool, key: Text),
) {
    let get = |name: &[u8]| {
        let mut value = Vec::new();
        // SAFETY: `append_to_vec` accepts a vector as `out`
        unsafe { (host.get)(name.into(), (&raw mut value).cast(), append_to_vec) };
        value
    };
    let get_bool = |name: &[u8]| {
        // SAFETY: the text lives during the call
        unsafe { (host.get_bool)(name.into()) }
    };
    let (sync, with_rom) = romm_config::media_settings(get, get_bool);
    for key in sync {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, false, key.as_bytes().into()) }
    }
    for key in with_rom {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, true, key.as_bytes().into()) }
    }
}

/// Gives a new random identifier of the device, in lowercase hex.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_client_device_id(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&romm_config::client_device_id()) }
}
