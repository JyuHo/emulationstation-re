//! What the pictures take in memory, which ones leave it when there are too many, and what they are read from.

use crate::list::List;
use crate::pictures::Pixels;
use crate::text::{Text, Texts};
use es_utils::texture_memory::{self, Kind, Memory, Stored};
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_texture_needs_smaller_copies(
    path: Text,
    size: Pixels,
    is_kept: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    texture_memory::needs_smaller_copies(unsafe { path.get() }, size.get(), is_kept)
}

#[repr(C)]
pub struct StoredData {
    size: Pixels,
    has_pixels: bool,
    is_on_card: bool,
    has_smaller_copies: bool,
    needs_smaller_copies: bool,
}

#[no_mangle]
pub extern "C" fn es_texture_memory(picture: StoredData, memory: Memory) -> usize {
    let picture = Stored {
        size: picture.size.get(),
        has_pixels: picture.has_pixels,
        is_on_card: picture.is_on_card,
        has_smaller_copies: picture.has_smaller_copies,
        needs_smaller_copies: picture.needs_smaller_copies,
    };
    texture_memory::used(&picture, memory)
}

/// Gives the pictures to remove from memory, among those of `sizes`.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_textures_to_release(
    sizes: List<usize>,
    total: usize,
    limit: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize),
) {
    // SAFETY: guaranteed by the caller
    for index in texture_memory::to_release(unsafe { sizes.get() }, total, limit) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, index) };
    }
}

#[repr(C)]
pub struct Source {
    kind: Kind,
    length: usize,
    index: i32,
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_texture_source(path: Text) -> Source {
    // SAFETY: guaranteed by the caller
    let (kind, length, index) = texture_memory::source(unsafe { path.get() });
    Source {
        kind,
        length,
        index,
    }
}

/// The first page of a comic, -1 if it has none.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_comic_cover(names: Texts) -> i32 {
    // SAFETY: guaranteed by the caller
    let cover = texture_memory::cover(&unsafe { names.get() });
    cover
        .and_then(|index| i32::try_from(index).ok())
        .unwrap_or(-1)
}
