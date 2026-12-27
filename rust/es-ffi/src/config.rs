//! The configuration of the system.

use crate::text::Text;
use es_utils::config;
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

#[repr(C)]
pub struct ConfigValue {
    key: Text,
    value: Text,
}

type AddValue = unsafe extern "C" fn(out: *mut c_void, key: Text, value: Text);

/// False if the file cannot be read.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_config_read(file: Text, out: *mut c_void, add: AddValue) -> bool {
    // SAFETY: guaranteed by the caller
    let path = Path::new(OsStr::from_bytes(unsafe { file.get() }));
    let Ok(text) = config::read(path) else {
        return false;
    };
    for (key, value) in config::values(&text) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, key.into(), value.into()) }
    }
    true
}

/// Writes the values that changed. False if the file does not exist, or cannot be written.
///
/// # Safety
/// The texts are valid, and `changes` points to `count` values.
#[no_mangle]
pub unsafe extern "C" fn es_config_save(
    file: Text,
    changes: *const ConfigValue,
    count: usize,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = Path::new(OsStr::from_bytes(unsafe { file.get() }));
    let changes = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(changes, count) }
    };
    let changes: Vec<_> = changes
        .iter()
        // SAFETY: guaranteed by the caller
        .map(|change| unsafe { (change.key.get(), change.value.get()) })
        .collect();
    config::save(path, &changes).is_ok()
}
