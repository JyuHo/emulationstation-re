//! INI files that C++ can change. The texts that a file gives are valid until it is changed.

use crate::text::{sink, Append, Text};
use es_utils::ini::Ini;
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_parse(text: Text) -> *mut Ini {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(Ini::parse(unsafe { text.get() })))
}

/// # Safety
/// `ini` comes from `es_ini_parse` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_ini_close(ini: *mut Ini) {
    if !ini.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(ini) });
    }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_get(ini: &Ini, section: Text, key: Text, value: &mut Text) -> bool {
    // SAFETY: guaranteed by the caller
    let found = unsafe { ini.get(section.get(), key.get()) };
    found.map(|found| *value = found.into()).is_some()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_has_section(ini: &Ini, section: Text) -> bool {
    // SAFETY: guaranteed by the caller
    ini.has_section(unsafe { section.get() })
}

/// The keys and the values of a section, one after the other.
///
/// # Safety
/// The section is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ini_entries(
    ini: &Ini,
    section: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (section, mut out) = unsafe { (section.get(), sink(out, append)) };
    for (key, value) in ini.entries(section) {
        out(key);
        out(value);
    }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_set(ini: &mut Ini, section: Text, key: Text, value: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { ini.set(section.get(), key.get(), value.get()) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_add_section(ini: &mut Ini, section: Text) {
    // SAFETY: guaranteed by the caller
    ini.add_section(unsafe { section.get() });
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_remove(ini: &mut Ini, section: Text, key: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { ini.remove(section.get(), key.get()) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_remove_section(ini: &mut Ini, section: Text) {
    // SAFETY: guaranteed by the caller
    ini.remove_section(unsafe { section.get() });
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ini_set_separator(ini: &mut Ini, separator: Text) {
    // SAFETY: guaranteed by the caller
    ini.set_separator(unsafe { separator.get() });
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ini_to_text(ini: &Ini, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&ini.to_text()) }
}
