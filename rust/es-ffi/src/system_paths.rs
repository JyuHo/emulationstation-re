//! Where the files of a system are.

use crate::text::{sink, Append, Text};
use es_utils::system_paths;
use std::ffi::c_void;

/// The file of es_systems.cfg. The result points into one of the given texts.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_config_path(
    custom: Text,
    custom_exists: bool,
    found: Text,
    fallback: Text,
) -> Text {
    // SAFETY: guaranteed by the caller
    let (custom, found, fallback) = unsafe { (custom.get(), found.get(), fallback.get()) };
    system_paths::config_path(custom, custom_exists, found, fallback).into()
}

/// Gives the gamelist.xml of a system.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_gamelist_path(
    root: Text,
    name: Text,
    data: Text,
    root_exists: bool,
    local_exists: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (root, name, data) = unsafe { (root.get(), name.get(), data.get()) };
    let path = system_paths::gamelist_path(root, name, data, root_exists, local_exists);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// Gives the theme.xml of a system.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_theme_path(
    root_theme: Text,
    root_exists: bool,
    local_theme: Text,
    local_exists: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (root_theme, local_theme) = unsafe { (root_theme.get(), local_theme.get()) };
    let path = system_paths::theme_path(root_theme, root_exists, local_theme, local_exists);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}
