//! Formatting and precedence of the runtime API keys.

use crate::text::{sink, Append, Text};
use es_utils::scraper_key_format as format;
use std::ffi::c_void;

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_url_encode(value: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (value, mut out) = unsafe { (value.get(), sink(out, append)) };
    out(&format::url_encode(value));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_screenscraper_login(
    id: Text,
    password: Text,
    compiled: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (id, password, compiled, mut out) =
        unsafe { (id.get(), password.get(), compiled.get(), sink(out, append)) };
    out(&format::screen_scraper_dev_login(id, password, compiled));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_gamesdb_key(
    user_key: Text,
    compiled: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (user_key, compiled, mut out) =
        unsafe { (user_key.get(), compiled.get(), sink(out, append)) };
    out(&format::games_db_api_key(user_key, compiled));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_hfs_login(
    user: Text,
    password: Text,
    compiled: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (user, password, compiled, mut out) = unsafe {
        (
            user.get(),
            password.get(),
            compiled.get(),
            sink(out, append),
        )
    };
    out(&format::hfs_db_login(user, password, compiled));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_cheevos_login(
    user: Text,
    web_api_key: Text,
    compiled: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (user, web_api_key, compiled, mut out) = unsafe {
        (
            user.get(),
            web_api_key.get(),
            compiled.get(),
            sink(out, append),
        )
    };
    out(&format::cheevos_login(user, web_api_key, compiled));
}
