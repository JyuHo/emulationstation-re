//! The stars of the games.

use es_utils::component::{Area, Pair};
use es_utils::image_layout::Corner;
use es_utils::rating;

/// Gives the side that is 0.
#[no_mangle]
pub extern "C" fn es_rating_size(size: &mut Pair, padding: &Area) {
    *size = rating::size(*size, *padding);
}

/// The corners of the stars that are filled, then those of the ones behind them.
#[no_mangle]
pub extern "C" fn es_rating_corners(
    size: &Pair,
    padding: &Area,
    value: f32,
    is_right: bool,
    out: &mut [Corner; 8],
) {
    *out = rating::corners(*size, *padding, value, is_right);
}

#[no_mangle]
pub extern "C" fn es_rating_next(value: f32) -> f32 {
    rating::next(value)
}
