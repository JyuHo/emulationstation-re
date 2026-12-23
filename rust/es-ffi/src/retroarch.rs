//! The files of `RetroArch`, for the launcher. The value that a file gives is valid until it is changed.

use crate::text::{sink, Append, Text};
use es_launch::retroarch::{Config, Cutout, Viewport};
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_parse(text: Text) -> *mut Config {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(Config::parse(unsafe { text.get() })))
}

/// # Safety
/// `config` comes from `es_retroarch_parse` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_close(config: *mut Config) {
    if !config.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(config) });
    }
}

/// # Safety
/// The key is valid.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_get(config: &Config, key: Text, value: &mut Text) -> bool {
    // SAFETY: guaranteed by the caller
    let found = config.get(unsafe { key.get() });
    found.map(|found| *value = found.into()).is_some()
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_set(config: &mut Config, key: Text, value: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { config.set(key.get(), value.get()) }
}

/// # Safety
/// The key is valid.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_remove(config: &mut Config, key: Text) {
    // SAFETY: guaranteed by the caller
    config.remove(unsafe { key.get() });
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_remove_starting_with(config: &mut Config, start: Text) {
    // SAFETY: guaranteed by the caller
    config.remove_starting_with(unsafe { start.get() });
}

#[no_mangle]
pub extern "C" fn es_retroarch_count(config: &Config) -> usize {
    config.count()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_retroarch_to_text(config: &Config, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&config.to_text()) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_cutout_parse(text: Text, cutout: &mut Cutout) -> bool {
    // SAFETY: guaranteed by the caller
    let found = Cutout::parse(unsafe { text.get() });
    found.map(|found| *cutout = found).is_some()
}

#[no_mangle]
pub extern "C" fn es_cutout_viewport(
    cutout: &Cutout,
    screen_width: i32,
    screen_height: i32,
    viewport: &mut Viewport,
) -> bool {
    let found = cutout.viewport(screen_width, screen_height);
    found.map(|found| *viewport = found).is_some()
}
