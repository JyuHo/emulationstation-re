//! The pixels of the decorations, for Windows.

use es_utils::overlay_pixels;
use std::slice::{from_raw_parts, from_raw_parts_mut};

/// # Safety
/// `picture` points to `from_width` * `from_height` pixels of 4 bytes and `window` to `width` * `height` other ones, that
/// nothing else uses during the call.
#[no_mangle]
pub unsafe extern "C" fn es_overlay_pixels(
    picture: *const u8,
    from_width: usize,
    from_height: usize,
    window: *mut u8,
    width: usize,
    height: usize,
) {
    if picture.is_null() || window.is_null() {
        return;
    }
    // SAFETY: guaranteed by the caller
    let (picture, window) = unsafe {
        (
            from_raw_parts(picture, from_width * from_height * 4),
            from_raw_parts_mut(window, width * height * 4),
        )
    };
    let sizes = [(from_width, from_height), (width, height)];
    overlay_pixels::fill(picture, window, sizes);
}
