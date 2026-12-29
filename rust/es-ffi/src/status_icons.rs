//! The battery and network icons of the status bar.

use crate::text::{Append, Text};
use es_utils::status_icons::{BatteryIcon, BatteryInfo, BatteryText, NetworkIcon};
use std::ffi::c_void;

/// `EsBatteryInfo` of `es_rust_status_icons.h`.
#[repr(C)]
pub struct FfiBatteryInfo {
    has_battery: bool,
    level: i32,
    is_charging: bool,
}

impl From<FfiBatteryInfo> for BatteryInfo {
    fn from(info: FfiBatteryInfo) -> Self {
        BatteryInfo {
            has_battery: info.has_battery,
            level: info.level,
            is_charging: info.is_charging,
        }
    }
}

/// `EsBatteryIconUpdate` of `es_rust_status_icons.h`.
#[repr(C)]
pub struct BatteryIconUpdate {
    updated: bool,
    visible: bool,
    sets_picture: bool,
}

/// `EsBatteryTextUpdate` of `es_rust_status_icons.h`.
#[repr(C)]
pub struct BatteryTextUpdate {
    updated: bool,
    visible: bool,
}

/// `EsNetworkIconUpdate` of `es_rust_status_icons.h`.
#[repr(C)]
pub struct NetworkIconUpdate {
    updated: bool,
    visible: bool,
}

unsafe fn append_text(append: Option<Append>, out: *mut c_void, text: &[u8]) {
    if let Some(append) = append {
        // SAFETY: the caller gives `out` and a function that accepts it
        unsafe { append(out, text.as_ptr(), text.len()) };
    }
}

#[no_mangle]
pub extern "C" fn es_battery_icon_new() -> *mut BatteryIcon {
    Box::into_raw(Box::new(BatteryIcon::new()))
}

/// # Safety
/// `icon` comes from `es_battery_icon_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_battery_icon_free(icon: *mut BatteryIcon) {
    if !icon.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(icon) });
    }
}

/// # Safety
/// `icon` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_battery_icon_set_battery(icon: &mut BatteryIcon, info: FfiBatteryInfo) {
    icon.set_battery(info.into());
}

/// # Safety
/// `icon` and the text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_battery_icon_set_path(icon: &mut BatteryIcon, which: u8, path: Text) {
    // SAFETY: guaranteed by the caller
    let path = unsafe { path.get() };
    icon.set_path(usize::from(which), path);
}

/// # Safety
/// `icon`, the text, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_battery_icon_update(
    icon: &mut BatteryIcon,
    show_battery: Text,
    query: Option<extern "C" fn() -> FfiBatteryInfo>,
    out: &mut BatteryIconUpdate,
    text_out: *mut c_void,
    append: Option<Append>,
) {
    // SAFETY: guaranteed by the caller
    let show_battery = unsafe { show_battery.get() };
    let update = icon.update(show_battery, || {
        query.map_or_else(BatteryInfo::default, |query| query().into())
    });
    *out = BatteryIconUpdate {
        updated: false,
        visible: false,
        sets_picture: false,
    };
    if let Some(update) = update {
        out.updated = true;
        out.visible = update.visible;
        if let Some(picture) = update.picture {
            out.sets_picture = true;
            // SAFETY: `text_out` and `append` are valid for the call
            unsafe { append_text(append, text_out, &picture) };
        }
    }
}

#[no_mangle]
pub extern "C" fn es_battery_text_new() -> *mut BatteryText {
    Box::into_raw(Box::new(BatteryText::new()))
}

/// # Safety
/// `text` comes from `es_battery_text_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_battery_text_free(text: *mut BatteryText) {
    if !text.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(text) });
    }
}

/// # Safety
/// `text` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_battery_text_set_battery(text: &mut BatteryText, info: FfiBatteryInfo) {
    text.set_battery(info.into());
}

/// # Safety
/// `text`, its text and `out` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_battery_text_update(
    text: &mut BatteryText,
    show_battery: Text,
    query: Option<extern "C" fn() -> FfiBatteryInfo>,
    out: &mut BatteryTextUpdate,
    text_out: *mut c_void,
    append: Option<Append>,
) {
    // SAFETY: guaranteed by the caller
    let show_battery = unsafe { show_battery.get() };
    let update = text.update(show_battery, || {
        query.map_or_else(BatteryInfo::default, |query| query().into())
    });
    *out = BatteryTextUpdate {
        updated: false,
        visible: false,
    };
    if let Some(update) = update {
        out.updated = true;
        out.visible = update.visible;
        // SAFETY: `text_out` and `append` are valid for the call
        unsafe { append_text(append, text_out, &update.text) };
    }
}

#[no_mangle]
pub extern "C" fn es_network_icon_new() -> *mut NetworkIcon {
    Box::into_raw(Box::new(NetworkIcon::new()))
}

/// # Safety
/// `icon` comes from `es_network_icon_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_network_icon_free(icon: *mut NetworkIcon) {
    if !icon.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(icon) });
    }
}

/// # Safety
/// `icon` is valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_icon_set_state(
    icon: &mut NetworkIcon,
    connected: bool,
    plane_mode: bool,
) {
    icon.set_state(connected, plane_mode);
}

/// # Safety
/// `icon` and the text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_icon_set_network_path(icon: &mut NetworkIcon, path: Text) {
    // SAFETY: guaranteed by the caller
    icon.set_network_path(unsafe { path.get() });
}

/// # Safety
/// `icon` and the text are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_icon_set_planemode_path(icon: &mut NetworkIcon, path: Text) {
    // SAFETY: guaranteed by the caller
    icon.set_planemode_path(unsafe { path.get() });
}

/// # Safety
/// `icon`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_network_icon_update(
    icon: &mut NetworkIcon,
    show_network: bool,
    out: &mut NetworkIconUpdate,
    text_out: *mut c_void,
    append: Option<Append>,
) {
    let update = icon.update(show_network);
    *out = NetworkIconUpdate {
        updated: false,
        visible: false,
    };
    if let Some(update) = update {
        out.updated = true;
        out.visible = update.visible;
        if let Some(picture) = update.picture {
            // SAFETY: `text_out` and `append` are valid for the call
            unsafe { append_text(append, text_out, &picture) };
        }
    }
}
