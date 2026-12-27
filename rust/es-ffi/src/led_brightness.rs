//! The brightness of the lights of the handheld consoles.

use crate::text::Text;
use es_utils::led::Color;
use es_utils::led_brightness;

/// Whether a light tells the brightness of all of them.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_is_main(light: Text, has_ring: bool) -> bool {
    // SAFETY: guaranteed by the caller
    led_brightness::is_main(unsafe { light.get() }, has_ring)
}

/// The brightness in percent, or -1 if it is not known.
#[no_mangle]
pub extern "C" fn es_led_percent(value: i32, most: i32) -> i32 {
    led_brightness::percent(value, most).unwrap_or(-1)
}

#[no_mangle]
pub extern "C" fn es_led_value(percent: i32, most: i32) -> i32 {
    led_brightness::value(percent, most)
}

/// Reads the color of the settings, or white.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_color(text: Text, color: &mut Color) {
    // SAFETY: guaranteed by the caller
    *color = led_brightness::color(unsafe { text.get() });
}

#[no_mangle]
pub extern "C" fn es_led_dim(color: &mut Color, percent: i32) {
    *color = led_brightness::dimmed(*color, percent);
}

/// 0 for a red light, 1 for a green one, 2 for a blue one, else -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_channel(light: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    led_brightness::channel(unsafe { light.get() }).map_or(-1, |channel| channel as i32)
}
