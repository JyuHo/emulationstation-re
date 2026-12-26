//! The logos of a carousel.

use es_utils::carousel_logos::{self, Carousel, Logo};
use std::ffi::c_void;

#[derive(Clone, Copy)]
#[repr(C)]
pub struct Range {
    pub first: i32,
    pub last: i32,
}

#[no_mangle]
pub extern "C" fn es_carousel_range(camera: f32, shown: i32, count: i32, velocity: i32) -> Range {
    let (first, last) = carousel_logos::range(camera, shown, count, velocity);
    Range { first, last }
}

/// Gives the logos in the order to draw them.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_carousel_logos(
    carousel: &Carousel,
    range: Range,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, logo: &Logo),
) {
    for logo in carousel.logos(range.first, range.last) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &logo) };
    }
}
