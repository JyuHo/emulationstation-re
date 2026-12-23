//! Web addresses.

use crate::text::{sink, Append, Text};
use es_utils::uri::Uri;
use std::ffi::c_void;

/// Gives the value of an argument, or nothing.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_uri_argument(url: Text, key: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, key, mut out) = unsafe { (url.get(), key.get(), sink(out, append)) };
    if let Some(value) = Uri::new(url).argument(key) {
        out(value);
    }
}

/// Gives the address with another value for an argument.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_uri_set_argument(
    url: Text,
    key: Text,
    value: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (url, key, value) = unsafe { (url.get(), key.get(), value.get()) };
    let mut uri = Uri::new(url);
    uri.set_argument(key, value);
    // SAFETY: guaranteed by the caller
    uri.write(unsafe { sink(out, append) });
}
