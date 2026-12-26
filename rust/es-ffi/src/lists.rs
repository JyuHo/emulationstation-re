//! How the lists and the carousels move.

use crate::text::{sink, Append, Text};
use es_utils::carousel::{self, Drag};
use es_utils::list_scroll::{self, Ends, Scroll, Style};
use std::ffi::c_void;

/// Starts to move, or stops with 0.
#[no_mangle]
pub extern "C" fn es_list_start(scroll: &mut Scroll, velocity: i32) {
    scroll.start(velocity);
}

/// The number of moves to do after this time.
#[no_mangle]
pub extern "C" fn es_list_update(
    scroll: &mut Scroll,
    elapsed: i32,
    count: i32,
    style: Style,
) -> i32 {
    scroll.update(elapsed, count, style)
}

/// The row after a move.
#[no_mangle]
pub extern "C" fn es_list_go(
    scroll: &mut Scroll,
    cursor: i32,
    by: i32,
    count: i32,
    ends: Ends,
) -> i32 {
    scroll.go(cursor, by, count, ends)
}

/// Gives the letters to show over a list that goes fast.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_list_letters(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (name, mut out) = unsafe { (name.get(), sink(out, append)) };
    out(&list_scroll::first_letters(name));
}

/// Where to go to be on an item by the shortest way.
#[no_mangle]
pub extern "C" fn es_carousel_nearest(from: f32, to: f32, count: f32) -> f32 {
    carousel::nearest(from, to, count)
}

/// The place at a time of the move, that goes from 0 to 1.
#[no_mangle]
pub extern "C" fn es_carousel_slide(from: f32, to: f32, count: f32, time: f32) -> f32 {
    carousel::slide(from, to, count, time)
}

/// The item ten further.
#[no_mangle]
pub extern "C" fn es_carousel_ten_further(cursor: i32, is_forward: bool, count: i32) -> i32 {
    carousel::ten_further(cursor, is_forward, count)
}

/// Moves a carousel with the mouse, and gives its item.
#[no_mangle]
pub extern "C" fn es_carousel_drag(drag: &Drag, place: &mut f32, count: i32) -> i32 {
    let (after, item) = drag.go(*place, count);
    *place = after;
    item
}
