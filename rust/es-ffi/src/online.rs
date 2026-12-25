//! Who the player is online

use crate::text::{sink, Append, Text};
use es_utils::online::{self, Key};
use es_utils::versus_search;
use std::ffi::c_void;

/// A new secret key, or nothing when the system gives no random number
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_new_key(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    if let Ok(key) = Key::random() {
        append(&key.text());
    }
}

/// The friend code of a key, or nothing when it is not a key
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_code(key: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (key, mut append) = unsafe { (key.get(), sink(out, append)) };
    if let Some(key) = Key::read(key) {
        append(&key.code());
    }
}

/// What to send so that the server removes the player, or nothing when it is not a key
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_forget(key: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (key, mut append) = unsafe { (key.get(), sink(out, append)) };
    if let Some(key) = Key::read(key) {
        append(&versus_search::forget(&key));
    }
}

/// What to send so that the server puts the player on another key, or nothing when one of them is not a key
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_replace(old: Text, new: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (old, new, mut append) = unsafe { (old.get(), new.get(), sink(out, append)) };
    if let (Some(old), Some(new)) = (Key::read(old), Key::read(new)) {
        append(&versus_search::replace(&old, &new));
    }
}

/// The key that was typed, as it is kept, or nothing when it is not a key
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_read_key(typed: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (typed, mut append) = unsafe { (typed.get(), sink(out, append)) };
    if let Some(key) = Key::read(typed) {
        append(&key.text());
    }
}

/// The name that was typed, as it is kept, or nothing when it is too short
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_online_name(typed: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (typed, mut append) = unsafe { (typed.get(), sink(out, append)) };
    if let Some(name) = online::name(typed) {
        append(name.as_bytes());
    }
}
