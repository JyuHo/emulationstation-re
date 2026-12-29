//! The colors between two others.

use es_utils::animation;

#[no_mangle]
pub extern "C" fn es_color_mix(first: u32, second: u32, percent: f32) -> u32 {
    animation::mix_colors(first, second, percent)
}
