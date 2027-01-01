//! The numbers of the buttons and axes of a pad, for the launcher.

use crate::list::List;
use crate::text::Text;
use es_utils::pad::{
    convert, convert_binding, digital_hats, same_numbering, uses_udev, valid_device_path, Axis,
    Layout, Orders,
};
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

/// The two orders of a pad, as `EsPadNumbering` of `es_rust_pad_layout.h`.
#[repr(C)]
pub struct PadNumbering {
    sdl_buttons: List<i32>,
    udev_buttons: List<i32>,
    sdl_axes: List<i32>,
    udev_axes: List<i32>,
    sdl_hats: List<i32>,
}

/// `EsPadConversion` of `es_rust_pad_layout.h`.
#[repr(C)]
pub struct Conversion {
    kept: bool,
    id: i32,
}

/// The same control in the other numbering.
///
/// # Safety
/// The lists of the layout are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_convert_binding(
    kind: u8,
    number: i32,
    layout: &PadNumbering,
    to_udev: bool,
) -> Conversion {
    // SAFETY: guaranteed by the caller
    let (sdl_buttons, udev_buttons, sdl_axes, udev_axes, sdl_hats) = unsafe {
        (
            layout.sdl_buttons.get(),
            layout.udev_buttons.get(),
            layout.sdl_axes.get(),
            layout.udev_axes.get(),
            layout.sdl_hats.get(),
        )
    };
    let orders = Orders {
        sdl_buttons,
        udev_buttons,
        sdl_axes,
        udev_axes,
        sdl_hats,
    };
    let converted = convert_binding(&orders, kind, number, to_udev);
    Conversion {
        kept: converted.is_some(),
        id: converted.unwrap_or_default(),
    }
}

/// Whether the two enumerations of a pad are the same.
///
/// # Safety
/// The lists of the layout are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_same_numbering(layout: &PadNumbering) -> bool {
    // SAFETY: guaranteed by the caller
    let (sdl_buttons, udev_buttons, sdl_axes, udev_axes, sdl_hats) = unsafe {
        (
            layout.sdl_buttons.get(),
            layout.udev_buttons.get(),
            layout.sdl_axes.get(),
            layout.udev_axes.get(),
            layout.sdl_hats.get(),
        )
    };
    let orders = Orders {
        sdl_buttons,
        udev_buttons,
        sdl_axes,
        udev_axes,
        sdl_hats,
    };
    same_numbering(&orders)
}

/// Whether SDL treats every hat of a pad as digital.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_digital_hats(value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    digital_hats(unsafe { value.get() })
}

/// Whether a device path is under `/dev/input`.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_device_path_ok(path: Text) -> bool {
    // SAFETY: guaranteed by the caller
    valid_device_path(unsafe { path.get() })
}

/// Whether the emulator reads the numbers of udev.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_uses_udev(emulator: Text) -> bool {
    // SAFETY: guaranteed by the caller
    uses_udev(unsafe { emulator.get() })
}
