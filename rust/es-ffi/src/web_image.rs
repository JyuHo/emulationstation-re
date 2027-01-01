//! Pictures read from the web.

use crate::text::{Append, Text};
use es_utils::web_image::{self, Choice, Files, WebImage};
use std::ffi::c_void;

/// `EsWebImageFiles` of `es_rust_web_image.h`.
#[repr(C)]
pub struct FileFunctions {
    context: *mut c_void,
    exists: Option<unsafe extern "C" fn(*mut c_void, Text) -> bool>,
    changed: Option<unsafe extern "C" fn(*mut c_void, Text) -> i64>,
    remove: Option<unsafe extern "C" fn(*mut c_void, Text)>,
}

struct Callbacks<'a> {
    functions: &'a FileFunctions,
}

impl Files for Callbacks<'_> {
    fn exists(&self, path: &[u8]) -> bool {
        let functions = self.functions;
        // SAFETY: the caller guarantees the functions are valid for the call
        functions.exists.is_some_and(|exists| {
            // SAFETY: guaranteed by the callers of the functions below
            unsafe { exists(functions.context, path.into()) }
        })
    }

    fn changed(&self, path: &[u8]) -> i64 {
        let functions = self.functions;
        // SAFETY: the caller guarantees the functions are valid for the call
        functions.changed.map_or(0, |changed| unsafe {
            changed(functions.context, path.into())
        })
    }

    fn remove(&self, path: &[u8]) {
        let functions = self.functions;
        // SAFETY: the caller guarantees the functions are valid for the call
        if let Some(remove) = functions.remove {
            // SAFETY: guaranteed by the caller
            unsafe { remove(functions.context, path.into()) };
        }
    }
}

fn give(bytes: &[u8], out: *mut c_void, add: Append) {
    if !bytes.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, bytes.as_ptr(), bytes.len()) };
    }
}

#[no_mangle]
pub extern "C" fn es_web_image_new(keep_in_cache_duration: f64) -> *mut WebImage {
    Box::into_raw(Box::new(WebImage::new(keep_in_cache_duration)))
}

/// # Safety
/// `image` comes from `es_web_image_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_free(image: *mut WebImage) {
    if !image.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(image) });
    }
}

/// Chooses what to do with an address. Returns an `EsWebImageChoice` of `es_rust_web_image.h`.
///
/// # Safety
/// The texts and `files` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_set_image(
    image: &mut WebImage,
    address: Text,
    cache_path: Text,
    now: i64,
    files: &FileFunctions,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let (address, cache_path) = unsafe { (address.get(), cache_path.get()) };
    let files = Callbacks { functions: files };
    match image.set_image(address, cache_path, now, &files) {
        Choice::NotRemote => 0,
        Choice::Ignore => 1,
        Choice::Local => 2,
        Choice::Queued => 3,
    }
}

/// # Safety
/// `image`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_local_file(
    image: &WebImage,
    out: *mut c_void,
    append: Append,
) {
    give(image.local_file(), out, append);
}

#[no_mangle]
pub extern "C" fn es_web_image_has_pending(image: &WebImage) -> bool {
    image.has_pending()
}

/// # Safety
/// `image`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_url_to_load(
    image: &WebImage,
    out: *mut c_void,
    append: Append,
) {
    give(image.url_to_load(), out, append);
}

/// # Safety
/// `image`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_take_url_to_load(
    image: &mut WebImage,
    out: *mut c_void,
    append: Append,
) {
    let url = image.take_url_to_load();
    give(&url, out, append);
}

#[no_mangle]
pub extern "C" fn es_web_image_wait_loaded(image: &WebImage) -> bool {
    image.wait_loaded()
}

#[no_mangle]
pub extern "C" fn es_web_image_set_wait_loaded(image: &mut WebImage, wait_loaded: bool) {
    image.set_wait_loaded(wait_loaded);
}

/// # Safety
/// `image` and `files` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_request_ready(
    image: &WebImage,
    success: bool,
    files: &FileFunctions,
) -> bool {
    image.request_ready(success, &Callbacks { functions: files })
}

/// # Safety
/// `image`, `cache_path`, `files` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_web_image_cleanup(
    image: &WebImage,
    cache_path: Text,
    files: &FileFunctions,
) {
    // SAFETY: guaranteed by the caller
    let cache_path = unsafe { cache_path.get() };
    image.cleanup(cache_path, &Callbacks { functions: files });
}

#[no_mangle]
pub extern "C" fn es_web_image_clip_area(
    x: f32,
    y: f32,
    width: f32,
    height: f32,
) -> web_image::ClipArea {
    web_image::clip_area(x, y, width, height)
}
