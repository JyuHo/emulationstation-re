//! The colors of what appears.

use es_utils::image_layout;

#[no_mangle]
pub extern "C" fn es_color_fade(color: u32, opacity: f32) -> u32 {
    image_layout::fade(color, opacity)
}

#[no_mangle]
pub extern "C" fn es_color_fade_text(color: u32, opacity: u8) -> u32 {
    image_layout::fade_text(color, opacity)
}
