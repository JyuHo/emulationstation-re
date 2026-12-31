//! The main window and its loop.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::light_guns::{self, Bar, Style};
use es_utils::main_window::{self, Layer, Page, PowerSaver, Rest, Statistics, Wait};
use es_utils::window::Frames;
use std::ffi::c_void;

/// Gives the time that goes by for what is in the window.
#[no_mangle]
pub extern "C" fn es_rest_advance(rest: &mut Rest, time: i32, average: i32) -> i32 {
    rest.advance(time, average)
}

/// Whether the clock has to be written again.
#[no_mangle]
pub extern "C" fn es_rest_clock_is_late(rest: &mut Rest, time: i32) -> bool {
    rest.clock_is_late(time)
}

/// Whether it is time for the screensaver.
#[no_mangle]
pub extern "C" fn es_rest_is_long(rest: &Rest, limit: u32) -> bool {
    rest.is_long(limit)
}

/// Whether ES falls asleep now.
#[no_mangle]
pub extern "C" fn es_rest_falls_asleep(rest: &mut Rest, limit: u32, is_allowed: bool) -> bool {
    rest.falls_asleep(limit, is_allowed)
}

/// The user did something. Returns whether ES wakes up.
#[no_mangle]
pub extern "C" fn es_rest_wakes(rest: &mut Rest) -> bool {
    rest.wakes()
}

/// Gives what to draw in the window, from the bottom.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_window_layers(
    pages: List<Page>,
    has_picture: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, layer: Layer, page: usize),
) {
    // SAFETY: guaranteed by the caller
    for (layer, page) in main_window::layers(unsafe { pages.get() }, has_picture) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, layer, page) };
    }
}

/// The first page to draw over a game.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_window_first_over_game(pages: List<Page>) -> usize {
    // SAFETY: guaranteed by the caller
    main_window::first_over_game(unsafe { pages.get() })
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_window_statistics(
    frames: &Frames,
    now: &Statistics,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(main_window::statistics(frames, now).as_bytes());
}

/// How long the loop waits for an event. `saver` is null when the power saver is off.
#[no_mangle]
pub extern "C" fn es_loop_wait(screensaver: i32, saver: Option<&PowerSaver>, still: i32) -> Wait {
    main_window::wait(screensaver, saver.copied(), still)
}

/// How long the loop sleeps after a frame that took `spent`.
#[no_mangle]
pub extern "C" fn es_loop_pause(limit: i32, is_drawn: bool, spent: i32) -> i32 {
    main_window::pause(limit, is_drawn, spent)
}

/// The color of the aim of a gun.
#[no_mangle]
pub extern "C" fn es_gun_aim_color(gun: usize, count: usize, is_pressed: bool) -> u32 {
    light_guns::aim_color(gun, count, is_pressed)
}

/// `EsGunBorderStyle` of `es_rust_main_window.h`.
#[repr(C)]
pub struct GunBorderStyle {
    mode: Text,
    size: Text,
    color: Text,
    ratio: Text,
}

/// `EsGunBorders` of `es_rust_main_window.h`.
#[repr(C)]
pub struct GunBorders {
    outer: [Bar; 4],
    inner: [Bar; 4],
    color: u32,
    margin: [i32; 2],
}

/// Returns whether there are borders: `borders` is then written.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_gun_borders(
    style: &GunBorderStyle,
    is_needed: bool,
    screen: &[i32; 2],
    borders: &mut GunBorders,
) -> bool {
    // SAFETY: guaranteed by the caller
    let style = unsafe {
        Style {
            mode: style.mode.get(),
            size: style.size.get(),
            color: style.color.get(),
            ratio: style.ratio.get(),
        }
    };
    let Some(found) = light_guns::borders(&style, is_needed, *screen) else {
        return false;
    };
    *borders = GunBorders {
        outer: found.outer,
        inner: found.inner,
        color: found.color,
        margin: found.margin,
    };
    true
}

/// Whether ES keeps the X11 driver on KDE Wayland for the control center.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_main_prefer_x11(
    has_video_driver: bool,
    has_es_wayland: bool,
    control_center: bool,
    desktop: Text,
    session: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (desktop, session) = unsafe { (desktop.get(), session.get()) };
    main_window::prefer_x11_on_kde(
        has_video_driver,
        has_es_wayland,
        control_center,
        desktop,
        session,
    )
}

/// Whether a video reached its duration.
#[no_mangle]
pub extern "C" fn es_video_should_stop(total: i32, duration: i32) -> bool {
    main_window::video_should_stop(total, duration)
}
