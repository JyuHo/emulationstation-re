//! A text in its rectangle.

use crate::text::{sink, Append, Text};
use es_utils::text_box::{self, Around, Lines, Moving};
use std::ffi::c_void;

/// Whether the text can have several lines. `inside` is the height without the padding.
#[no_mangle]
pub extern "C" fn es_text_has_lines(
    lines: Lines,
    moves_sideways: bool,
    height: f32,
    inside: i32,
    line: f32,
) -> bool {
    text_box::has_lines(lines, moves_sideways, height, inside, line)
}

/// Gives the first line of a text. If it `is_cut`, "..." replaces what does not fit. True if it is larger than
/// `width`.
///
/// # Safety
/// The text is valid, `measure` accepts `font` and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_text_one_line(
    text: Text,
    width: i32,
    is_cut: bool,
    font: *mut c_void,
    measure: unsafe extern "C" fn(font: *mut c_void, text: Text) -> f32,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (text, mut out) = unsafe { (text.get(), sink(out, append)) };
    // SAFETY: guaranteed by the caller
    let measure = |part: &[u8]| unsafe { measure(font, part.into()) };
    let line = text_box::one_line(text, width, is_cut, measure);
    out(&line.text);
    line.is_long
}

/// The height of the lines that are whole in `height`.
#[no_mangle]
pub extern "C" fn es_text_whole_lines(height: i32, line: f32) -> i32 {
    text_box::whole_lines(height, line)
}

#[no_mangle]
pub extern "C" fn es_moving_go_around(moving: &mut Moving, elapsed: i32, line: &Around) {
    moving.go_around(elapsed, line);
}

#[no_mangle]
pub extern "C" fn es_moving_go_down(
    moving: &mut Moving,
    elapsed: i32,
    length: i32,
    room: i32,
    delay: i32,
    speed: i32,
) {
    moving.go_down(elapsed, length, room, delay, speed);
}

#[no_mangle]
pub extern "C" fn es_moving_start(delay: i32, speed: i32) -> Moving {
    Moving::start(delay, speed)
}
