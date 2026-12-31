//! The checks of the network thread: the battery of the pads and the token of RetroAchievements.

use crate::text::Text;
use es_utils::network_thread::{self, Pad};

/// `EsNetworkPad` of `es_rust.h`.
#[repr(C)]
pub struct PadView {
    id: i32,
    name: Text,
    device: Text,
    status: Text,
    path: Text,
    battery: i32,
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_pad_battery(status: Text, battery: i32) -> i32 {
    // SAFETY: guaranteed by the caller
    network_thread::pad_battery(unsafe { status.get() }, battery)
}

/// # Safety
/// The pads are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_pad_changed(old: &PadView, new: &PadView) -> bool {
    // SAFETY: guaranteed by the caller
    let old = unsafe {
        Pad {
            id: old.id,
            name: old.name.get(),
            device: old.device.get(),
            status: old.status.get(),
            path: old.path.get(),
            battery: old.battery,
        }
    };
    // SAFETY: guaranteed by the caller
    let new = unsafe {
        Pad {
            id: new.id,
            name: new.name.get(),
            device: new.device.get(),
            status: new.status.get(),
            path: new.path.get(),
            battery: new.battery,
        }
    };
    network_thread::pad_changed(&old, &new)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_token_changed(token: Text, saved: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (token, saved) = unsafe { (token.get(), saved.get()) };
    network_thread::token_changed(token, saved)
}

/// Whether the list of pads changed between two readings.
///
/// # Safety
/// The arrays are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_pads_changed(
    old: *const PadView,
    old_count: usize,
    new: *const PadView,
    new_count: usize,
) -> bool {
    let old = if old_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(old, old_count) }
    };
    let new = if new_count == 0 {
        &[][..]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(new, new_count) }
    };
    let convert = |pads: &[PadView]| -> Vec<Pad> {
        pads.iter()
            .map(|pad| {
                // SAFETY: guaranteed by the caller
                unsafe {
                    Pad {
                        id: pad.id,
                        name: pad.name.get(),
                        device: pad.device.get(),
                        status: pad.status.get(),
                        path: pad.path.get(),
                        battery: pad.battery,
                    }
                }
            })
            .collect()
    };
    network_thread::pads_changed(&convert(old), &convert(new))
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_cheevos_check_enabled(
    enabled: bool,
    username: Text,
    password: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    network_thread::cheevos_check_enabled(enabled, unsafe { username.get() }, unsafe {
        password.get()
    })
}
