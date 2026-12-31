//! MD5 and SHA-256. The state lives in the C++ object, which can be copied like any value.

use crate::bytes;
use crate::text::{sink, Append, Text};
use es_utils::md5::Md5;
use es_utils::os::OsStrExt;
use es_utils::sha256::Sha256;
use std::ffi::c_void;
use std::ffi::OsStr;
use std::fmt::Write;
use std::path::Path;

#[no_mangle]
pub extern "C" fn es_md5_new() -> Md5 {
    Md5::new()
}

/// # Safety
/// `md5` comes from `es_md5_new`; `data` points to `length` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_md5_update(md5: &mut Md5, data: *const u8, length: usize) {
    // SAFETY: guaranteed by the caller
    md5.update(unsafe { bytes(data, length) });
}

#[no_mangle]
pub extern "C" fn es_md5_digest(md5: &Md5, digest: &mut [u8; 16]) {
    *digest = md5.digest();
}

#[no_mangle]
pub extern "C" fn es_sha256_new() -> Sha256 {
    Sha256::new()
}

/// # Safety
/// `sha` comes from `es_sha256_new`; `data` points to `length` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_sha256_update(sha: &mut Sha256, data: *const u8, length: usize) {
    // SAFETY: guaranteed by the caller
    sha.update(unsafe { bytes(data, length) });
}

#[no_mangle]
pub extern "C" fn es_sha256_digest(sha: &Sha256, digest: &mut [u8; 32]) {
    *digest = sha.digest();
}

/// False when the file cannot be read; `digest` is then left alone.
///
/// # Safety
/// `path` points to `length` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_sha256_file(
    path: *const u8,
    length: usize,
    digest: &mut [u8; 32],
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = OsStr::from_bytes(unsafe { bytes(path, length) });
    match Sha256::of_file(Path::new(path)) {
        Ok(result) => {
            *digest = result;
            true
        }
        Err(_) => false,
    }
}

/// False when the file cannot be read; `digest` is then left alone.
///
/// # Safety
/// `path` points to `length` bytes.
#[no_mangle]
pub unsafe extern "C" fn es_md5_file(
    path: *const u8,
    length: usize,
    digest: &mut [u8; 16],
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = OsStr::from_bytes(unsafe { bytes(path, length) });
    let result = Md5::of_file(Path::new(path));
    result.map(|value| *digest = value).is_ok()
}

/// Gives the MD5 of a text in hexadecimal.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_md5_text(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut md5 = Md5::new();
    // SAFETY: guaranteed by the caller
    md5.update(unsafe { text.get() });
    let mut hex = String::new();
    for byte in md5.digest() {
        let _ = write!(hex, "{byte:02x}");
    }
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(hex.as_bytes()) }
}
