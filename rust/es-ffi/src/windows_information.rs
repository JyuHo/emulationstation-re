//! The values about Windows of the system information page.

use crate::text::{sink, Append, Text, Texts};
use es_utils::system_information;
use std::ffi::c_void;

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_version_text(
    product: Text,
    version: Text,
    build: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (product, version, build) = unsafe { (product.get(), version.get(), build.get()) };
    let text = system_information::windows_version_text(product, version, build);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_processor_text(
    name: Text,
    identifier: Text,
    architecture: Text,
    logical_processors: u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, identifier, architecture) =
        unsafe { (name.get(), identifier.get(), architecture.get()) };
    let text = system_information::windows_processor_text(
        name,
        identifier,
        architecture,
        logical_processors,
    );
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_memory_text(
    total_physical_bytes: u64,
    out: *mut c_void,
    append: Append,
) {
    let text = system_information::windows_memory_text(total_physical_bytes);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_windows_graphics_text(
    devices: Texts,
    fallback: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (devices, fallback) = unsafe { (devices.get(), fallback.get()) };
    let text = system_information::windows_graphics_text(&devices, fallback);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}
