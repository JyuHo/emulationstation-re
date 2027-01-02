//! The requests of the saves and of the medias of a RomM server.

use crate::text::{sink, Append, Text};
use es_utils::romm_download;
use std::ffi::c_void;

/// # Safety
/// The path is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_media_path(url: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (url, mut out) = unsafe { (url.get(), sink(out, append)) };
    out(&romm_download::media_path(url));
}
