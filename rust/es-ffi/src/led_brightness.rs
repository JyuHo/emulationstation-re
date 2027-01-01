//! The brightness of the lights of the handheld consoles.

use crate::text::{sink, Append, Text, Texts};
use es_utils::led::Color;
use es_utils::led_brightness;
use std::ffi::c_void;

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

/// The brightness kept in the settings: 100 when it is empty.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_setting_percent(setting: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    led_brightness::setting_percent(unsafe { setting.get() })
}

/// Keeps a brightness between 0 and 100.
#[no_mangle]
pub extern "C" fn es_led_clamp_percent(percent: i32) -> i32 {
    led_brightness::clamp_percent(percent)
}

/// The branch that writes the brightness of a light.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_led_brightness_target(name: Text, brightness_path: Text) -> u8 {
    // SAFETY: guaranteed by the caller
    let (name, brightness_path) = unsafe { (name.get(), brightness_path.get()) };
    led_brightness::target(name, brightness_path) as u8
}

/// The main brightness light and its paths.
#[repr(C)]
pub struct MainBrightnessData {
    directory: Text,
    brightness: Text,
    maximum: Text,
}

/// Finds the first light that gives the brightness of all of them.
///
/// # Safety
/// The list is valid, `exists` accepts `context` and a text valid during the call, and `set` accepts `out` and
/// copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_led_resolve_brightness(
    directories: Texts,
    has_ring: bool,
    context: *mut c_void,
    exists: unsafe extern "C" fn(context: *mut c_void, path: Text) -> bool,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, main: &MainBrightnessData),
) -> bool {
    // SAFETY: guaranteed by the caller
    let directories = unsafe { directories.get() };
    let found = led_brightness::main_brightness(&directories, has_ring, |path| {
        // SAFETY: guaranteed by the caller; the path is only used during the call
        unsafe { exists(context, path.into()) }
    });
    let Some(main) = found else {
        return false;
    };
    let data = MainBrightnessData {
        directory: main.directory.as_slice().into(),
        brightness: main.brightness.as_slice().into(),
        maximum: main.maximum.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) };
    true
}

/// Writes the brightness path of a light of the `rgb:l`/`rgb:r` pair; false for another light.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_led_rgb_brightness_path(
    light: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let light = unsafe { light.get() };
    let Some(path) = led_brightness::rgb_brightness_path(light) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) };
    true
}

/// Gives the brightness files of the addressable lights to the red, green and blue outputs.
///
/// # Safety
/// The list is valid, and `add` accepts each of the three outputs.
#[no_mangle]
pub unsafe extern "C" fn es_led_addressable_files(
    entries: Texts,
    red: *mut c_void,
    green: *mut c_void,
    blue: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let entries = unsafe { entries.get() };
    let files = led_brightness::addressable_files(&entries);
    let outputs = [red, green, blue];
    for (channel, target) in outputs.into_iter().enumerate() {
        // SAFETY: guaranteed by the caller
        let mut give = unsafe { sink(target, add) };
        for file in &files[channel] {
            give(file);
        }
    }
}
