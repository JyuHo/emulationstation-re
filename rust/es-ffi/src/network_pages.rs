//! The pages of the Wi-Fi and Bluetooth.

use crate::settings_page::Label;
use crate::text::{sink, Append, Texts};
use es_utils::network_pages::{self as pages, DeviceAction};
use es_utils::theme_page::Shown;
use std::ffi::c_void;

/// The name of the slot of a network, in the settings.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_slot(place: usize, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&pages::wifi_slot(place)) }
}

/// Gives the slots of the settings that have a network, in order.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_slots(settings: Texts, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    let (settings, mut out) = unsafe { (settings.get(), sink(out, add)) };
    for slot in pages::wifi_slots(settings.into_iter()) {
        out(slot);
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_free_wifi_slot(used: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&pages::free_wifi_slot(&used.get())) }
}

#[repr(C)]
pub struct DeviceChoice {
    action: DeviceAction,
    button: Label,
    question: Label,
}

#[repr(C)]
pub struct DeviceChoices {
    choices: [DeviceChoice; 2],
}

/// The buttons of a Bluetooth device: constants.
#[no_mangle]
pub extern "C" fn es_device_choices(is_connected: bool) -> DeviceChoices {
    let choices = pages::device_choices(is_connected);
    DeviceChoices {
        choices: choices.map(|choice| DeviceChoice {
            action: choice.action,
            button: Shown::from(choice.button).into(),
            question: Shown::from(choice.question).into(),
        }),
    }
}
