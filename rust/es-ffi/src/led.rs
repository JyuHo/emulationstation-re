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

/// Whether the light is a monochrome one.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_is_monochrome(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    led::is_monochrome(unsafe { name.get() })
}

/// Whether the light is one of the five script colour models.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_uses_script_colours(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    led::uses_script_colours(unsafe { name.get() })
}

/// Writes "rg55g1" when the joypad file exists; false otherwise.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_led_special(
    led_set_exists: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    let Some(name) = led::special(led_set_exists) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(name) };
    true
}

/// The driver when no unified light was found; writes "notfound" when there is none.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_led_fallback(
    found_addressable: bool,
    out: *mut c_void,
    append: Append,
) -> u8 {
    let (driver, name) = led::fallback(found_addressable);
    if !name.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(name) };
    }
    driver as u8
}

/// Keeps a colour between 0 and 255.
#[no_mangle]
pub extern "C" fn es_led_clamp_colour(color: &mut [i32; 3]) {
    *color = led::clamp_color(*color);
}

/// The power state of the monochrome LEDs: 1 when a component is on.
#[no_mangle]
pub extern "C" fn es_led_monochrome_power(red: i32, green: i32, blue: i32) -> i32 {
    led::monochrome_power([red, green, blue])
}

/// Gives the paths of the Ayn Odin monochrome LEDs for `suffix`.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_led_mono_node_paths(suffix: Text, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    let suffix = unsafe { suffix.get() };
    let paths = led::mono_node_paths(suffix);
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for path in &paths {
        add(path);
    }
}

/// Classifies a `/sys/class/leds` entry.
///
/// # Safety
/// The text is valid, `exists` accepts `context` and a text valid during the call, and `append` accepts `name`.
#[no_mangle]
pub unsafe extern "C" fn es_led_scan(
    light: u8,
    entry: Text,
    context: *mut c_void,
    exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
    name: *mut c_void,
    append: Append,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let entry = unsafe { entry.get() };
    let found = led::scan_entry(Light::from_number(light), entry, |path| {
        // SAFETY: guaranteed by the caller; the path is only used during the call
        unsafe { exists(context, path.into()) }
    });
    match found {
        led::EntryScan::Other => led::Scan::Other as u8,
        led::EntryScan::Addressable => led::Scan::Addressable as u8,
        led::EntryScan::Found(scan, light_name) => {
            // SAFETY: guaranteed by the caller
            let mut give = unsafe { sink(name, append) };
            give(&light_name);
            scan as u8
        }
    }
}

/// The branch that writes the colours of a light.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_colour_target(driver: u8, name: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    led::colour_target(led::Driver::from_number(driver), name) as u8
}

/// The branch that reads the colours of a light.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_read_plan(driver: u8, name: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    led::read_plan(led::Driver::from_number(driver), name) as u8
}

/// Whether a light is one of the `rgb:l`/`rgb:r` pair.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_rgb_pair(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    led::is_rgb_pair(unsafe { path.get() })
}
