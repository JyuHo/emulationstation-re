//! What the commands of the system answer, and the access to the file manager of the web API.

use crate::text::{sink, Append, Text};
use es_utils::http_access;
use es_utils::services::{self, Device};
use std::ffi::c_void;

/// `EsServiceList`
fn list(what: i32, text: &[u8], name: &[u8]) -> Vec<Vec<u8>> {
    match what {
        0 => services::lines(text).map(<[u8]>::to_vec).collect(),
        1 => services::wifi_networks(text),
        2 => services::bluetooth_devices(text)
            .flat_map(|(address, name)| [address.to_vec(), name.to_vec()])
            .collect(),
        3 => services::sound_outputs(text),
        4 => services::sound_profiles(text),
        5 => services::keyboard_layouts(text),
        6 => services::keyboard_layout_codes(text),
        7 => services::keyboard_variants(text, name),
        8 => services::keyboard_codes(text),
        _ => Vec::new(),
    }
}

/// `EsServiceValue`
fn value(what: i32, text: &[u8], name: &[u8]) -> Vec<u8> {
    match what {
        0 => services::first_line(text).to_vec(),
        1 => services::wifi_connected(text),
        2 => services::sound_card(text, name),
        3 => services::sound_profile(text, name),
        4 => services::keyboard_setting(text, name).to_vec(),
        _ => Vec::new(),
    }
}

/// Gives each item of an answer.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_service_list(
    what: i32,
    text: Text,
    name: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let mut add = sink(out, add);
        for item in list(what, text.get(), name.get()) {
            add(&item);
        }
    }
}

/// Gives one thing of an answer.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_service_value(
    what: i32,
    text: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&value(what, text.get(), name.get())) }
}

#[repr(C)]
pub struct BluetoothDevice {
    address: Text,
    name: Text,
    icon: Text,
    paired: bool,
    connected: bool,
}

/// The result points into the texts.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_bluetooth_device(
    text: Text,
    address: Text,
    name: Text,
) -> BluetoothDevice {
    // SAFETY: guaranteed by the caller
    let device = unsafe { Device::read(text.get(), address.get(), name.get()) };
    BluetoothDevice {
        address: device.address.into(),
        name: device.name.into(),
        icon: device.icon.into(),
        paired: device.is_paired,
        connected: device.is_connected,
    }
}

/// # Safety
/// The device and the text are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bluetooth_xml(
    device: &BluetoothDevice,
    status: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let device = Device {
            address: device.address.get(),
            name: device.name.get(),
            icon: device.icon.get(),
            is_paired: device.paired,
            is_connected: device.connected,
        };
        sink(out, append)(&device.xml(status.get()));
    }
}

/// Returns false if the path leaves the folder.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_http_resolve_path(
    root: Text,
    relative: Text,
    must_exist: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let path = unsafe { http_access::resolve(root.get(), relative.get(), must_exist) };
    if let Some(path) = &path {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(path) }
    }
    path.is_some()
}

/// Gives a value of `HttpFileAccess::Access`.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_http_access(
    address: Text,
    host: Text,
    authorization: Text,
    password: Text,
) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe {
        http_access::check(
            address.get(),
            host.get(),
            authorization.get(),
            password.get(),
        ) as i32
    }
}
