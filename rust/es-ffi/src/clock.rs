//! The clock at the bottom of the screen.

use crate::text::Append;
use es_utils::clock;
use es_utils::time::Date;
use std::ffi::c_void;

/// `EsClockUpdate` of `es_rust_clock.h`.
#[repr(C)]
pub struct ClockUpdate {
    visible: bool,
    has_text: bool,
}

/// Gives the visibility of the clock, and its new text when it changed.
///
/// # Safety
/// `elapsed`, `out` and `append` are valid. `now` is called when the time is needed.
#[no_mangle]
pub unsafe extern "C" fn es_clock_update(
    elapsed: &mut i32,
    delta: i32,
    draw_clock: bool,
    clock_12: bool,
    now: Option<extern "C" fn() -> Date>,
    out: &mut ClockUpdate,
    text_out: *mut c_void,
    append: Option<Append>,
) {
    let update = clock::update(elapsed, delta, draw_clock, clock_12, || {
        now.map_or(
            Date {
                year: 0,
                month: 0,
                day: 1,
                hour: 0,
                minute: 0,
                second: 0,
            },
            |now| now(),
        )
    });
    *out = ClockUpdate {
        visible: update.visible,
        has_text: update.text.is_some(),
    };
    if let (Some(text), Some(append)) = (&update.text, append) {
        // SAFETY: guaranteed by the caller
        unsafe { append(text_out, text.as_ptr(), text.len()) };
    }
}
