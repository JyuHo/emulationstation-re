//! The checks of the network thread: the battery of the pads and the token of RetroAchievements.

use crate::text::Text;
use es_utils::network_thread::{self, Pad};

/// `EsNetworkPad` of `es_rust.h`.
#[repr(C)]
pub struct PadView {
    pub(crate) id: i32,
    pub(crate) name: Text,
    pub(crate) device: Text,
    pub(crate) status: Text,
    pub(crate) path: Text,
    pub(crate) battery: i32,
}

impl PadView {
    /// # Safety
    /// The texts are valid during `'a`.
    pub(crate) unsafe fn read<'a>(&self) -> Pad<'a> {
        // SAFETY: guaranteed by the caller
        unsafe {
            Pad {
                id: self.id,
                name: self.name.get(),
                device: self.device.get(),
                status: self.status.get(),
                path: self.path.get(),
                battery: self.battery,
            }
        }
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_pad_battery(status: Text, battery: i32) -> i32 {
    // SAFETY: guaranteed by the caller
    network_thread::pad_battery(unsafe { status.get() }, battery)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_token_changed(token: Text, saved: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (token, saved) = unsafe { (token.get(), saved.get()) };
    network_thread::token_changed(token, saved)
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
