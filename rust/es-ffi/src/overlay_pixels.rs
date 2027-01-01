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
    let Some(picture_length) = from_width
        .checked_mul(from_height)
        .and_then(|count| count.checked_mul(4))
    else {
        return;
    };
    let Some(window_length) = width
        .checked_mul(height)
        .and_then(|count| count.checked_mul(4))
    else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let (picture, window) = unsafe {
        (
            from_raw_parts(picture, picture_length),
            from_raw_parts_mut(window, window_length),
        )
    };
    let sizes = [(from_width, from_height), (width, height)];
    overlay_pixels::fill(picture, window, sizes);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn overflowing_sizes_do_nothing() {
        let picture = 0u8;
        let mut window = 0u8;
        // SAFETY: overflowing sizes return before the slices are made
        unsafe {
            es_overlay_pixels(&picture, usize::MAX, 2, &mut window, 1, 1);
            es_overlay_pixels(&picture, 1, usize::MAX, &mut window, 1, 1);
            es_overlay_pixels(&picture, 1, 1, &mut window, usize::MAX, 2);
            es_overlay_pixels(&picture, 1, 1, &mut window, 1, usize::MAX);
        }
        assert_eq!(window, 0);
    }
}
