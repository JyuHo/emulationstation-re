//! The progress that the notifications of the content installer show.

use crate::text::{sink, Append, Text};
use es_utils::content_installer;
use std::ffi::c_void;

/// Reads the text before `>>>` and gives the percentage. False when there is no `>>>`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_content_installer_progress(
    info: Text,
    percent: &mut i32,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let info = unsafe { info.get() };
    match content_installer::progress(info) {
        Some((text, value)) => {
            *percent = value;
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&text) };
            true
        }
        None => false,
    }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_content_installer_counter(
    current: i32,
    size: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&content_installer::counter(current, size)) }
}
