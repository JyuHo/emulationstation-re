//! How a picture or a video fills its place.

use crate::pictures::LimitData;
use es_utils::component::{Area, Pair};
use es_utils::image_layout::{self, Corner, Image};

/// Finds the size and the cut for a texture of this size.
#[no_mangle]
pub extern "C" fn es_image_resize(image: &mut Image, texture: &Pair) {
    image.resize(*texture);
}

#[no_mangle]
pub extern "C" fn es_image_shown_size(image: &Image, out: &mut Pair) {
    *out = image.shown_size();
}

/// The size to load the picture at. False for its own size.
#[no_mangle]
pub extern "C" fn es_image_loaded_size(
    image: &Image,
    screen: &Pair,
    limit: &mut LimitData,
) -> bool {
    let size = image.loaded_size(*screen);
    if let Some(size) = size {
        *limit = size.into();
    }
    size.is_some()
}

#[no_mangle]
pub extern "C" fn es_image_corners(image: &Image, texture: &Pair, out: &mut [Corner; 4]) {
    *out = image.corners(*texture);
}

#[no_mangle]
pub extern "C" fn es_image_rounded(image: &Image, out: &mut Area) {
    *out = image.rounded();
}

/// `horizontal` and `vertical`: -1 for the start, 0 for the middle, 1 for the end. Gives two moves.
#[no_mangle]
pub extern "C" fn es_image_alignment(
    image: &Image,
    horizontal: i8,
    vertical: i8,
    out: &mut [Pair; 2],
) {
    *out = image.alignment([horizontal, vertical]);
}

#[no_mangle]
pub extern "C" fn es_image_radius(asked: f32, width: f32, height: f32) -> f32 {
    image_layout::radius(asked, [width, height])
}

#[no_mangle]
pub extern "C" fn es_color_fade(color: u32, opacity: f32) -> u32 {
    image_layout::fade(color, opacity)
}

#[no_mangle]
pub extern "C" fn es_color_fade_text(color: u32, opacity: u8) -> u32 {
    image_layout::fade_text(color, opacity)
}

#[no_mangle]
pub extern "C" fn es_image_opacity(own: u8, faded: u8) -> f32 {
    image_layout::picture_opacity(own, faded)
}

#[no_mangle]
pub extern "C" fn es_video_opacity(time: f32) -> f32 {
    image_layout::video_opacity(time)
}

/// Gives the color at the top, then the one at the bottom.
#[no_mangle]
pub extern "C" fn es_image_reflection(color: u32, opacity: f32, parts: &Pair, out: &mut [u32; 2]) {
    *out = image_layout::reflection(color, opacity, *parts);
}
