//! The content of files. An error gives an empty content, or false.

use crate::text::{sink, Append, Text};
use es_utils::files::{self, Info};
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// # Safety
/// The text is valid during `'a`.
unsafe fn path<'a>(path: Text) -> &'a Path {
    // SAFETY: guaranteed by the caller
    Path::new(OsStr::from_bytes(unsafe { path.get() }))
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_text(file: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&files::read_text(path(file))) }
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_lines(file: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { files::lines(&files::read_text(path(file))).for_each(sink(out, append)) }
}

/// # Safety
/// The path is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_file_bytes(file: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&files::read_bytes(path(file))) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_file_write(file: Text, content: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { std::fs::write(path(file), content.get()).is_ok() }
}

/// # Safety
/// The paths are valid.
#[no_mangle]
pub unsafe extern "C" fn es_file_copy(from: Text, to: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { files::copy(path(from), path(to)).is_ok() }
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_file_crc32(file: Text, crc: &mut u32) -> bool {
    // SAFETY: guaranteed by the caller
    let result = files::crc32_of_file(unsafe { path(file) });
    result.map(|value| *crc = value).is_ok()
}

/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_file_info(file: Text, info: &mut Info) -> bool {
    // SAFETY: guaranteed by the caller
    let result = files::info(unsafe { path(file) });
    result.map(|value| *info = value).is_ok()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_size_text(size: u64, unit: usize, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(files::size_text(size, unit).as_bytes()) }
}

/// # Safety
/// The data is valid.
#[no_mangle]
pub unsafe extern "C" fn es_crc32(crc: u32, data: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    es_utils::crc32::update(crc, unsafe { data.get() })
}
