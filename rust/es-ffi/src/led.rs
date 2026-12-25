//! The colored lights of the handheld consoles.

use crate::text::{sink, Append, Text};
use es_utils::led::{self, Light};
use std::ffi::c_void;

/// What a light of `/sys/class/leds` is.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_light(path: Text) -> Light {
    // SAFETY: guaranteed by the caller
    led::light(unsafe { path.get() })
}

/// Reads a color. False, and the color stays the same, if the text is not one.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_read(text: Text, color: &mut led::Color) -> bool {
    // SAFETY: guaranteed by the caller
    let read = led::read(unsafe { text.get() });
    if let Some(read) = read {
        *color = read;
    }
    read.is_some()
}

/// Gives the text for a light, with its colors in the order of `channels`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_led_write(
    color: &led::Color,
    channels: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(led::write(*color, channels.get()).as_bytes()) }
}
