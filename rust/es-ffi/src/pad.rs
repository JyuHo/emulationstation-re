//! The numbers of the buttons and axes of a pad, for the launcher.

use crate::list::List;
use es_utils::pad::{convert, Axis, Layout};
use std::ffi::c_void;

/// Receives a list of codes, only valid during the call.
type Codes = unsafe extern "C" fn(out: *mut c_void, codes: *const i32, count: usize);

/// Gives the buttons of SDL, those of udev, the axes of SDL, those of udev, then the hats of SDL.
///
/// # Safety
/// The lists are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_layout(
    keys: List<i32>,
    axes: List<Axis>,
    are_hats_digital: bool,
    out: *mut c_void,
    add: Codes,
) {
    // SAFETY: guaranteed by the caller
    let layout = unsafe { Layout::new(keys.get(), axes.get(), are_hats_digital) };
    let buttons = [layout.sdl_buttons, layout.udev_buttons];
    let axes = [layout.sdl_axes, layout.udev_axes, layout.sdl_hats];
    for codes in buttons.iter().chain(&axes) {
        // SAFETY: guaranteed by the caller; `add` copies the codes
        unsafe { add(out, codes.as_ptr(), codes.len()) }
    }
}

/// -1 when the second order does not have it.
///
/// # Safety
/// The lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_convert(number: i32, from: List<i32>, to: List<i32>) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { convert(number, from.get(), to.get()) }.unwrap_or(-1)
}
