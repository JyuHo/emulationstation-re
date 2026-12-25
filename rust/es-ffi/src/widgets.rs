//! The frames, the stars of the games and the bars of the lists.

use crate::text::Text;
use es_utils::component::{Area, Pair};
use es_utils::frame;
use es_utils::image_layout::Corner;
use es_utils::rating;
use es_utils::scrollbar::{Range, Showing, Side};

/// The nine parts of a frame, row after row, each with its four corners.
#[no_mangle]
pub extern "C" fn es_frame_parts(
    size: &Pair,
    corner: &Pair,
    padding: &Area,
    texture: &Pair,
    out: &mut [[Corner; 4]; 9],
) {
    *out = frame::nine_parts(*size, *corner, *padding, *texture);
}

/// How much of the first color there is in a color that goes to another one and back.
#[no_mangle]
pub extern "C" fn es_frame_pulse(time: f32, duration: f32) -> f32 {
    frame::pulse(time, duration)
}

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

/// 1 if the bar is on the other side, plus 2 if it is out of the list.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_scrollbar_side(text: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    let side = Side::read(unsafe { text.get() });
    u8::from(side.is_reversed) + 2 * u8::from(side.is_outer)
}

#[no_mangle]
pub extern "C" fn es_scrollbar_place(
    side: u8,
    list: &Area,
    screen: &Pair,
    thickness: f32,
    is_vertical: bool,
    out: &mut Area,
) {
    let side = Side {
        is_reversed: side & 1 != 0,
        is_outer: side & 2 != 0,
    };
    *out = side.place(*list, *screen, thickness, is_vertical);
}

/// The start and the length of the part that moves.
#[no_mangle]
pub extern "C" fn es_scrollbar_thumb(range: &Range, length: f32, side: i32, out: &mut Pair) {
    *out = range.thumb(length, side);
}

#[no_mangle]
pub extern "C" fn es_scrollbar_show() -> Showing {
    Showing::START
}

/// False once the bar has just disappeared.
#[no_mangle]
pub extern "C" fn es_scrollbar_update(showing: &mut Showing, elapsed: i32) -> bool {
    showing.update(elapsed)
}

#[no_mangle]
pub extern "C" fn es_scrollbar_opacity(showing: Showing) -> f32 {
    showing.opacity()
}
