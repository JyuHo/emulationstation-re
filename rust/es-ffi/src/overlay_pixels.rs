//! The pixels of the decorations, for Windows, X11 and Wayland.

use es_launch::bezel::Cutout;
use es_utils::overlay_pixels;
use std::slice::{from_raw_parts, from_raw_parts_mut};

/// `EsBezelCutout`.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct CutoutData {
    width: i32,
    height: i32,
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
}

impl From<CutoutData> for Cutout {
    fn from(cutout: CutoutData) -> Self {
        Cutout {
            width: cutout.width,
            height: cutout.height,
            left: cutout.left,
            top: cutout.top,
            right: cutout.right,
            bottom: cutout.bottom,
        }
    }
}

impl From<Cutout> for CutoutData {
    fn from(cutout: Cutout) -> Self {
        CutoutData {
            width: cutout.width,
            height: cutout.height,
            left: cutout.left,
            top: cutout.top,
            right: cutout.right,
            bottom: cutout.bottom,
        }
    }
}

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

/// The same stretching and flipping as `es_overlay_pixels`, with the pixels in the native ARGB order of X11.
///
/// # Safety
/// `picture` points to `from_width` * `from_height` pixels of 4 bytes and `window` to `width` * `height` other ones, that
/// nothing else uses during the call.
#[no_mangle]
pub unsafe extern "C" fn es_overlay_pixels_native(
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
    overlay_pixels::fill_native(picture, window, sizes);
}

/// The cutout of a decoration from the text of its `.info` file, with the defaults of the Wayland overlay.
///
/// # Safety
/// The text is valid during the call, or null when its length is 0.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_cutout(text: *const u8, length: usize) -> CutoutData {
    let text = if text.is_null() || length == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { crate::bytes(text, length) }
    };
    Cutout::from_info(text).into()
}

/// Fills a Wayland overlay from a top-row-first RGBA picture, scaled around the cutout and premultiplied.
///
/// # Safety
/// The picture and pixels buffers are valid for their dimensions and nothing else uses them during the call.
#[no_mangle]
pub unsafe extern "C" fn es_bezel_overlay_pixels(
    picture: *const u8,
    picture_width: i32,
    picture_height: i32,
    pixels: *mut u8,
    width: i32,
    height: i32,
    cutout: Option<&CutoutData>,
) {
    let Some(cutout) = cutout else {
        return;
    };
    if picture.is_null()
        || pixels.is_null()
        || picture_width <= 0
        || picture_height <= 0
        || width <= 0
        || height <= 0
    {
        return;
    }
    let Some(picture_len) = (picture_width as usize)
        .checked_mul(picture_height as usize)
        .and_then(|count| count.checked_mul(4))
    else {
        return;
    };
    let Some(pixel_len) = (width as usize)
        .checked_mul(height as usize)
        .and_then(|count| count.checked_mul(4))
    else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let (picture, pixels) = unsafe {
        (
            from_raw_parts(picture, picture_len),
            from_raw_parts_mut(pixels, pixel_len),
        )
    };
    Cutout::from(*cutout).fill_overlay(
        picture,
        (picture_width, picture_height),
        pixels,
        (width, height),
    );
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
            es_overlay_pixels_native(&picture, usize::MAX, 2, &mut window, 1, 1);
            es_overlay_pixels_native(&picture, 1, usize::MAX, &mut window, 1, 1);
            es_overlay_pixels_native(&picture, 1, 1, &mut window, usize::MAX, 2);
            es_overlay_pixels_native(&picture, 1, 1, &mut window, 1, usize::MAX);
        }
        assert_eq!(window, 0);
    }
}
