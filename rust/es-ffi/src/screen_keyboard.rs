//! The keyboard on the screen.

use crate::text::{sink, Append, ByValue, Text, Texts};
use es_utils::screen_keyboard::{self, Direction, Place};
use std::ffi::c_void;

/// The first key if this one is not on the keyboard.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_find(name: Text) -> Place {
    // SAFETY: guaranteed by the caller
    screen_keyboard::find_key(unsafe { name.get() }).unwrap_or(Place { x: 0, y: 0 })
}

#[no_mangle]
pub extern "C" fn es_keyboard_key(place: Place) -> Text {
    place.key().as_bytes().into()
}

#[no_mangle]
pub extern "C" fn es_keyboard_move(place: Place, ByValue(direction): ByValue<Direction>) -> Place {
    place.moved(direction)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_paint(
    svg: Text,
    active: Texts,
    taken: Texts,
    current: Place,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (svg, active, taken) = unsafe { (svg.get(), active.get(), taken.get()) };
    let painted = screen_keyboard::paint(svg, &active, &taken, current.key().as_bytes());
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&painted) };
}
