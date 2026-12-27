//! Paths, without the disk.

use crate::text::{sink, Append, Text};
use es_utils::path;
use std::ffi::c_void;

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_generic(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path::generic(path.get())) }
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_normalize(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path::normalize(&path::generic(path.get()))) }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_path_is_absolute(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { path::is_absolute(path.get()) }
}

/// # Safety
/// The path is valid. The result points into it.
#[no_mangle]
pub unsafe extern "C" fn es_path_parent(path: Text) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { path::parent(path.get()) }.into()
}

/// # Safety
/// The path is valid. The result points into it.
#[no_mangle]
pub unsafe extern "C" fn es_path_file_name(path: Text) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { path::file_name(path.get()) }.into()
}

/// # Safety
/// The path is valid. The result points into it.
#[no_mangle]
pub unsafe extern "C" fn es_path_stem(path: Text) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { path::stem(path.get()) }.into()
}

/// # Safety
/// The path is valid. The result points into it, unless it is empty.
#[no_mangle]
pub unsafe extern "C" fn es_path_extension(path: Text, with_point: bool) -> Text {
    // SAFETY: guaranteed by the caller
    unsafe { path::extension(path.get(), with_point) }.into()
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_change_extension(
    path: Text,
    extension: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path::change_extension(path.get(), extension.get())) }
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_names(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { path::names(&path::generic(path.get())).for_each(sink(out, append)) }
}

/// # Safety
/// The paths are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_combine(
    folder: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path::combine(folder.get(), name.get())) }
}

/// # Safety
/// The paths are valid, and `rest` can be written. It then points into `path`.
#[no_mangle]
pub unsafe extern "C" fn es_path_remove_common(path: Text, common: Text, rest: *mut Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let inside = path::remove_common(path.get(), common.get());
        *rest = inside.unwrap_or(path.get()).into();
        inside.is_some()
    }
}

/// # Safety
/// The paths are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_create_relative(
    path: Text,
    folder: Text,
    home: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path::create_relative(path.get(), folder.get(), home.get())) }
}

/// # Safety
/// The paths are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_path_resolve(
    path: Text,
    folder: Text,
    home: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe {
        let (resolved, unfinished) = path::resolve(path.get(), folder.get(), home.get());
        sink(out, append)(&resolved);
        unfinished
    }
}

/// What ES can do with a file, from its extension.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_path_media(path: Text) -> path::Media {
    // SAFETY: guaranteed by the caller
    path::media(unsafe { path.get() })
}
