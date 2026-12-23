//! ZIP archives and gzip data. C++ keeps an open archive as a pointer, and gives it back to be closed.

use crate::text::{sink, Append, Text};
use es_utils::inflate::gunzip;
use es_utils::zip::Archive;
use std::ffi::{c_void, OsStr};
use std::io;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

#[repr(C)]
pub struct ZipEntry {
    name: Text,
    compressed_size: u64,
    size: u64,
    crc: u32,
}

/// The date and the time of DOS, in local time.
#[repr(C)]
pub struct DosTime {
    date: u16,
    time: u16,
}

type AddEntry = unsafe extern "C" fn(out: *mut c_void, entry: &ZipEntry);
/// Returns how much was used: anything but `length` stops the reading.
type Write =
    unsafe extern "C" fn(out: *mut c_void, place: u64, data: *const c_void, length: usize) -> usize;

/// # Safety
/// The text is valid during `'a`.
unsafe fn path<'a>(path: Text) -> &'a Path {
    // SAFETY: guaranteed by the caller
    Path::new(OsStr::from_bytes(unsafe { path.get() }))
}

/// Null if the file is not a ZIP archive. The result must be given to `es_zip_close`.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_zip_open(file: Text) -> *mut Archive {
    // SAFETY: guaranteed by the caller
    match Archive::open(unsafe { path(file) }) {
        Ok(archive) => Box::into_raw(Box::new(archive)),
        Err(_) => std::ptr::null_mut(),
    }
}

/// # Safety
/// `archive` comes from `es_zip_open` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_zip_close(archive: *mut Archive) {
    if !archive.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(archive) });
    }
}

/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_zip_entries(archive: &Archive, out: *mut c_void, add: AddEntry) {
    for entry in archive.entries() {
        let entry = ZipEntry {
            name: entry.name.as_slice().into(),
            compressed_size: entry.compressed_size,
            size: entry.size,
            crc: entry.crc,
        };
        // SAFETY: guaranteed by the caller; `add` copies the name
        unsafe { add(out, &entry) }
    }
}

/// False if there is no such entry, if it is damaged, or if `write` stopped the reading.
///
/// # Safety
/// The name is valid, and `write` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_zip_read(
    archive: &Archive,
    name: Text,
    out: *mut c_void,
    write: Write,
) -> bool {
    // SAFETY: guaranteed by the caller
    let Some(entry) = archive.find(unsafe { name.get() }) else {
        return false;
    };
    let result = archive.read(entry, |place, piece| {
        // SAFETY: guaranteed by the caller
        let used = unsafe { write(out, place, piece.as_ptr().cast(), piece.len()) };
        if used == piece.len() {
            Ok(())
        } else {
            Err(io::ErrorKind::WriteZero.into())
        }
    });
    result.is_ok()
}

/// Extracts an entry in `file`, and gives the time the file should have.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_zip_extract(
    archive: &Archive,
    name: Text,
    file: Text,
    time: &mut DosTime,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, file) = unsafe { (name.get(), path(file)) };
    let Some(entry) = archive.find(name) else {
        return false;
    };
    *time = DosTime {
        date: entry.date,
        time: entry.time,
    };
    archive.extract(entry, file).is_ok()
}

/// # Safety
/// The data is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gunzip(data: Text, out: *mut c_void, append: Append) -> bool {
    // SAFETY: guaranteed by the caller
    match gunzip(unsafe { data.get() }) {
        Some(content) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(out, append)(&content) };
            true
        }
        None => false,
    }
}
