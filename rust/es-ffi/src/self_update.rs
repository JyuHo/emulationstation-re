//! Installing an update of EmulationStation-RE.

use crate::text::{sink, Append, Text};
use es_utils::self_update;
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_can_install(platform: Text, has_pkexec: bool) -> bool {
    // SAFETY: guaranteed by the caller
    self_update::can_install(unsafe { platform.get() }, has_pkexec)
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_platform_command(
    helper: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let helper = unsafe { helper.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&self_update::platform_command(helper)) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_install_command(
    helper: Text,
    channel: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (helper, channel) = unsafe { (helper.get(), channel.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&self_update::install_command(helper, channel)) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_platform(output: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let output = unsafe { output.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&self_update::platform(output)) }
}

#[no_mangle]
pub extern "C" fn es_self_update_unauthorized(code: i32) -> bool {
    self_update::unauthorized(code)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_should_notify(
    release_version: Text,
    current: Text,
    notified: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (release_version, current, notified) =
        unsafe { (release_version.get(), current.get(), notified.get()) };
    self_update::should_notify(release_version, current, notified)
}
