//! The media that a RomM server says it stores for a page of games.

use crate::text::Text;
use es_utils::json::Json;
use es_utils::json_view::View;
use es_utils::romm_stored_media;
use std::ffi::c_void;

/// Gives each stored media: the rom, the resource path and its size.
///
/// # Safety
/// `node` is in the document and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_stored_media_read(
    json: &Json,
    node: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, rom: i32, path: Text, size: i64),
) {
    for (rom, path, size) in romm_stored_media::read(View::at(json, node)) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, rom, path.as_slice().into(), size) }
    }
}
