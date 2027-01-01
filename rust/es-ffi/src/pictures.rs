//! The size and the pixels of the pictures.

use crate::text::Text;
use es_utils::pictures::{self, Colors, Limit};

/// `EsPixels` of `es_rust.h`: a size in whole pixels.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Pixels {
    width: i32,
    height: i32,
}

/// `EsArea` of `es_rust.h`: a size with decimals.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Area {
    width: f32,
    height: f32,
}

/// `EsPictureLimit` of `es_rust.h`.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct LimitData {
    width: f32,
    height: f32,
    covers: bool,
}

impl From<(i32, i32)> for Pixels {
    fn from((width, height): (i32, i32)) -> Self {
        Self { width, height }
    }
}

impl From<(f32, f32)> for Area {
    fn from((width, height): (f32, f32)) -> Self {
        Self { width, height }
    }
}

impl From<Limit> for LimitData {
    fn from(limit: Limit) -> Self {
        let (width, height) = limit.size;
        Self {
            width,
            height,
            covers: limit.covers,
        }
    }
}

impl Pixels {
    pub fn get(self) -> (i32, i32) {
        (self.width, self.height)
    }
}

impl Area {
    pub fn get(self) -> (f32, f32) {
        (self.width, self.height)
    }
}

impl LimitData {
    pub fn get(self) -> Limit {
        Limit {
            size: (self.width, self.height),
            covers: self.covers,
        }
    }
}

#[no_mangle]
pub extern "C" fn es_picture_fit(size: Area, limit: LimitData) -> Area {
    pictures::fit(size.get(), limit.get()).into()
}

#[no_mangle]
pub extern "C" fn es_picture_fit_pixels(size: Pixels, limit: Pixels, covers: bool) -> Pixels {
    pictures::fit_pixels(size.get(), limit.get(), covers).into()
}

#[no_mangle]
pub extern "C" fn es_picture_kept_size(size: Pixels, limit: LimitData, screen: Pixels) -> Pixels {
    pictures::kept_size(size.get(), limit.get(), screen.get()).into()
}

/// # Safety
/// `pixels` points to `width` * `height` pixels of 4 bytes, that nothing else uses during the call.
#[no_mangle]
pub unsafe extern "C" fn es_picture_flip(pixels: *mut u8, width: usize, height: usize) {
    if pixels.is_null() {
        return;
    }
    let Some(length) = width
        .checked_mul(height)
        .and_then(|count| count.checked_mul(4))
    else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let pixels = unsafe { std::slice::from_raw_parts_mut(pixels, length) };
    pictures::flip(pixels, width);
}

/// Gives the new value of each level of color. 0 if the colors stay as they are, 1 if they are to be changed with
/// the table, -1 if a table is not enough.
///
/// # Safety
/// The file is valid.
#[no_mangle]
pub unsafe extern "C" fn es_png_colors(file: Text, table: &mut [u8; 256]) -> i32 {
    // SAFETY: guaranteed by the caller
    match pictures::png_colors(unsafe { file.get() }) {
        Colors::AsTheyAre => 0,
        Colors::Table(levels) => {
            *table = *levels;
            1
        }
        Colors::Unknown => -1,
    }
}

/// # Safety
/// The file is valid.
#[no_mangle]
pub unsafe extern "C" fn es_is_png(file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    pictures::is_png(unsafe { file.get() })
}

/// # Safety
/// `pixels` points to `count` pixels of 4 bytes, that nothing else uses during the call.
#[no_mangle]
pub unsafe extern "C" fn es_pixels_change(pixels: *mut u8, count: usize, table: &[u8; 256]) {
    if pixels.is_null() {
        return;
    }
    let Some(length) = count.checked_mul(4) else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let pixels = unsafe { std::slice::from_raw_parts_mut(pixels, length) };
    pictures::change_colors(pixels, table);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn overflowing_sizes_do_nothing() {
        let mut pixel = 0u8;
        let table = [0u8; 256];
        // SAFETY: overflowing sizes return before the slices are made
        unsafe {
            es_picture_flip(&mut pixel, usize::MAX, 2);
            es_picture_flip(&mut pixel, 1, usize::MAX);
            es_picture_flip(&mut pixel, 1 << (usize::BITS - 1), 4);
            es_pixels_change(&mut pixel, usize::MAX / 2 + 1, &table);
            es_pixels_change(std::ptr::null_mut(), 1, &table);
        }
        assert_eq!(pixel, 0);
    }
}
