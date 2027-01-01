//! Installing an update of EmulationStation-RE.

use crate::text::{sink, Append, Text};
use es_utils::{downloads, self_update};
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

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_is_safe_part(text: Text) -> bool {
    // SAFETY: guaranteed by the caller
    self_update::is_safe_part(unsafe { text.get() })
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_channel(choice: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let choice = unsafe { choice.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(self_update::channel(choice)) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_package_url(
    releases: Text,
    channel: Text,
    tag: Text,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (releases, channel, tag, file) =
        unsafe { (releases.get(), channel.get(), tag.get(), file.get()) };
    let url = downloads::package_url(releases, channel, tag, file);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&url) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_windows_platform(
    has_uninstaller: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(self_update::windows_platform(has_uninstaller)) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_windows_can_install(platform: Text) -> bool {
    // SAFETY: guaranteed by the caller
    self_update::windows_can_install(unsafe { platform.get() })
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_self_update_in_path_command(
    program: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let program = unsafe { program.get() };
    let command = self_update::in_path_command(program);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&command) }
}

#[no_mangle]
pub extern "C" fn es_self_update_exit_code(status: i32) -> i32 {
    self_update::exit_code(status)
}
