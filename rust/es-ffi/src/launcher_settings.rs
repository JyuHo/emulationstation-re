//! The settings of es-launcher, resolved game > system > global.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_launch::launch::Settings;
use std::collections::BTreeMap;
use std::ffi::c_void;

/// `EsLauncherSetting`.
#[repr(C)]
pub struct Setting {
    key: Text,
    value: Text,
}

/// `EsLauncherSettingsLayers`.
#[repr(C)]
pub struct SettingsLayers {
    global: List<Setting>,
    system: List<Setting>,
    game: List<Setting>,
}

/// # Safety
/// The layers and their texts are valid during `'a`.
unsafe fn settings<'a>(layers: &'a SettingsLayers) -> Settings<'a> {
    let layer = |layer: &'a List<Setting>| -> BTreeMap<&'a [u8], &'a [u8]> {
        // SAFETY: guaranteed by the caller
        let items = unsafe { layer.get() };
        items
            .iter()
            .map(|item| {
                // SAFETY: guaranteed by the caller
                unsafe { (item.key.get(), item.value.get()) }
            })
            .collect()
    };
    Settings {
        layers: [
            layer(&layers.game),
            layer(&layers.system),
            layer(&layers.global),
        ],
    }
}

/// The value of `key`, or false when it is not set.
///
/// # Safety
/// The layers, key and `append` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_launcher_settings_get(
    layers: &SettingsLayers,
    key: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (settings, key) = unsafe { (settings(layers), key.get()) };
    let Some(value) = settings.get_bytes(key) else {
        return false;
    };
    // SAFETY: guaranteed by the caller; `append` copies the value
    unsafe { sink(out, append)(value) };
    true
}

/// A boolean option, with its fallback.
///
/// # Safety
/// The layers and key are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_launcher_settings_bool(
    layers: &SettingsLayers,
    key: Text,
    fallback: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (settings, key) = unsafe { (settings(layers), key.get()) };
    settings.is_on_bytes(key, fallback)
}

/// A whole number option, with its fallback.
///
/// # Safety
/// The layers and key are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_launcher_settings_int(
    layers: &SettingsLayers,
    key: Text,
    fallback: i32,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (settings, key) = unsafe { (settings(layers), key.get()) };
    settings.number_bytes(key, fallback)
}

/// The options whose key starts with `prefix`, without it, in sorted order.
///
/// # Safety
/// The layers and prefix are valid, and `add` accepts `out` and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_launcher_settings_prefix(
    layers: &SettingsLayers,
    prefix: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, key: Text, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let (settings, prefix) = unsafe { (settings(layers), prefix.get()) };
    for (key, value) in settings.starting_with_bytes(prefix) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, key.into(), value.into()) };
    }
}
