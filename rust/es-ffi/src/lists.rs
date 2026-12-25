//! How the lists and the carousels move.

use crate::text::{sink, Append, Text};
use es_utils::carousel::{self, Drag};
use es_utils::list_scroll::{self, Ends, Rows, Scroll, Style};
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

/// Gives the first row to draw, and the one after the last.
#[no_mangle]
pub extern "C" fn es_list_range(
    rows: &Rows,
    camera: f32,
    lines: i32,
    more: i32,
    out: &mut [i32; 2],
) {
    *out = rows.range(camera, lines, more);
}

/// Where the list is to have this row in the middle.
#[no_mangle]
pub extern "C" fn es_list_camera(rows: &Rows, cursor: i32) -> f32 {
    rows.camera(cursor)
}

/// The same with rows that do not have the same height. `start` is where the row is.
///
/// # Safety
/// `heights` has `count` items.
#[no_mangle]
pub unsafe extern "C" fn es_list_camera_of(
    heights: *const f32,
    count: usize,
    cursor: usize,
    start: f32,
    seen: f32,
) -> f32 {
    let heights = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(heights, count) }
    };
    list_scroll::camera(heights, cursor, start, seen)
}

/// Moves a list with the mouse. False if it is entirely seen.
#[no_mangle]
pub extern "C" fn es_list_drag(camera: &mut f32, by: i32, total: f32, seen: f32) -> bool {
    let place = list_scroll::dragged(*camera, by, total, seen);
    if let Some(place) = place {
        *camera = place;
    }
    place.is_some()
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
