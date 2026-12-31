//! Pure rules of the system API: the screen backlight and the name of the application.

use crate::text::{sink, Append, Text};
use es_utils::api_system;
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_brightness_percent(value: i32, max: i32) -> i32 {
    api_system::screen_percent(value, max)
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_brightness_value(
    percent: i32,
    max: i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    match api_system::screen_value(percent, max) {
        Some(value) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&value) };
            true
        }
        None => false,
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_application_name(
    about_info: Text,
    version: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (about_info, version) = unsafe { (about_info.get(), version.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&api_system::application_name(about_info, version)) }
}
