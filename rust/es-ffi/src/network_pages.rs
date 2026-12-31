//! The pages of the Wi-Fi and Bluetooth.

use crate::settings_page::Label;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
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

/// The settings of the Wi-Fi. The callbacks are those of SystemConf.
#[repr(C)]
pub struct WifiHost {
    context: *mut c_void,
    get: unsafe extern "C" fn(context: *mut c_void, key: Text, out: *mut c_void, append: Append),
    set: unsafe extern "C" fn(context: *mut c_void, key: Text, value: Text),
    keys: unsafe extern "C" fn(
        context: *mut c_void,
        prefix: Text,
        out: *mut c_void,
        add: unsafe extern "C" fn(out: *mut c_void, key: Text),
    ),
}

unsafe fn setting(host: &WifiHost, key: &[u8]) -> Vec<u8> {
    let mut value: Vec<u8> = Vec::new();
    // SAFETY: guaranteed by the caller
    unsafe {
        (host.get)(
            host.context,
            key.into(),
            (&raw mut value).cast(),
            append_to_vec,
        )
    };
    value
}

unsafe extern "C" fn collect_key(out: *mut c_void, key: Text) {
    // SAFETY: guaranteed by the caller
    unsafe { (*out.cast::<Vec<Vec<u8>>>()).push(key.get().to_vec()) };
}

unsafe fn keys(host: &WifiHost, prefix: &[u8]) -> Vec<Vec<u8>> {
    let mut found: Vec<Vec<u8>> = Vec::new();
    // SAFETY: guaranteed by the caller
    unsafe {
        (host.keys)(
            host.context,
            prefix.into(),
            (&raw mut found).cast(),
            collect_key,
        )
    };
    found
}

/// The slots that have a network, in the order of their numbers.
unsafe fn slots(host: &WifiHost) -> Vec<Vec<u8>> {
    // SAFETY: guaranteed by the caller
    let found = unsafe { keys(host, b"wifi") };
    let mut values: Vec<Vec<u8>> = Vec::with_capacity(found.len());
    for key in &found {
        // SAFETY: guaranteed by the caller
        values.push(unsafe { setting(host, key) });
    }
    let key_refs: Vec<&[u8]> = found.iter().map(Vec::as_slice).collect();
    let value_refs: Vec<&[u8]> = values.iter().map(Vec::as_slice).collect();
    let used = pages::used_wifi_slots(&key_refs, &value_refs);
    used.into_iter().map(<[u8]>::to_vec).collect()
}

/// Gives the slots that have a network, sorted.
///
/// # Safety
/// The host callbacks are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_all(host: &WifiHost, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    let slots = unsafe { slots(host) };
    // SAFETY: guaranteed by the caller
    let mut add = unsafe { sink(out, add) };
    for slot in &slots {
        add(slot);
    }
}

/// Gives the first free slot.
///
/// # Safety
/// The host callbacks are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_first_free(host: &WifiHost, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let used = unsafe { slots(host) };
    let refs: Vec<&[u8]> = used.iter().map(Vec::as_slice).collect();
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&pages::free_wifi_slot(&refs)) }
}

/// Gives the key of a network. False if it is not saved.
///
/// # Safety
/// The host callbacks and the text are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_key_of(
    host: &WifiHost,
    ssid: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let ssid = unsafe { ssid.get() };
    // SAFETY: guaranteed by the caller
    let used = unsafe { slots(host) };
    let mut found = None;
    for slot in &used {
        // SAFETY: guaranteed by the caller
        let name = unsafe { setting(host, &[slot.as_slice(), b".ssid"].concat()) };
        if name == ssid {
            // SAFETY: guaranteed by the caller
            found = Some(unsafe { setting(host, &[slot.as_slice(), b".key"].concat()) });
            break;
        }
    }
    if let Some(key) = &found {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(key) }
    }
    found.is_some()
}

/// Gives the state of the saved networks.
///
/// # Safety
/// The host callbacks are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_state(host: &WifiHost, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let used = unsafe { slots(host) };
    let mut values: Vec<(Vec<u8>, Vec<u8>)> = Vec::with_capacity(used.len());
    for slot in &used {
        // SAFETY: guaranteed by the caller
        let ssid = unsafe { setting(host, &[slot.as_slice(), b".ssid"].concat()) };
        // SAFETY: guaranteed by the caller
        let key = unsafe { setting(host, &[slot.as_slice(), b".key"].concat()) };
        values.push((ssid, key));
    }
    let entries: Vec<(&[u8], &[u8], &[u8])> = used
        .iter()
        .zip(&values)
        .map(|(slot, (ssid, key))| (slot.as_slice(), ssid.as_slice(), key.as_slice()))
        .collect();
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&pages::wifi_state_text(&entries)) }
}

/// Numbers the networks again, clearing the old slots first.
///
/// # Safety
/// The host callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_compact(host: &WifiHost) {
    // SAFETY: guaranteed by the caller
    let used = unsafe { slots(host) };
    let mut values: Vec<(Vec<u8>, Vec<u8>)> = Vec::with_capacity(used.len());
    for slot in &used {
        // SAFETY: guaranteed by the caller
        let ssid = unsafe { setting(host, &[slot.as_slice(), b".ssid"].concat()) };
        // SAFETY: guaranteed by the caller
        let key = unsafe { setting(host, &[slot.as_slice(), b".key"].concat()) };
        values.push((ssid, key));
    }
    let entries: Vec<(&[u8], &[u8], &[u8])> = used
        .iter()
        .zip(&values)
        .map(|(slot, (ssid, key))| (slot.as_slice(), ssid.as_slice(), key.as_slice()))
        .collect();
    for (slot, ssid, key) in pages::wifi_compact_writes(&entries) {
        let ssid_key = [slot.as_slice(), b".ssid"].concat();
        let key_key = [slot.as_slice(), b".key"].concat();
        // SAFETY: guaranteed by the caller
        unsafe {
            (host.set)(
                host.context,
                ssid_key.as_slice().into(),
                ssid.as_slice().into(),
            );
            (host.set)(
                host.context,
                key_key.as_slice().into(),
                key.as_slice().into(),
            );
        }
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_label(
    ssid: Text,
    connected: Text,
    connected_label: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let label = pages::wifi_label(unsafe { ssid.get() }, unsafe { connected.get() }, unsafe {
        connected_label.get()
    });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&label) }
}

/// The place of the network to select, clamped to the entry that adds one.
#[no_mangle]
pub extern "C" fn es_wifi_selected_index(cursor: i32, slot_count: usize) -> usize {
    pages::wifi_selected_index(cursor, slot_count)
}

/// Gives the label of the empty list of networks.
#[no_mangle]
pub extern "C" fn es_wifi_empty_label() -> Label {
    Shown::from(pages::wifi_empty()).into()
}

/// Whether the chosen network is already the one in use.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_wifi_already_connected(ssid: Text, connected: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (ssid, connected) = unsafe { (ssid.get(), connected.get()) };
    pages::wifi_already_connected(ssid, connected)
}

/// The name of a paired device, with its state when it is connected.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bluetooth_device_name(
    name: Text,
    connected: bool,
    connected_suffix: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, suffix) = unsafe { (name.get(), connected_suffix.get()) };
    let label = pages::bluetooth_device_name(name, connected, suffix);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&label) }
}

/// The icon of a device, or `unknown`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_bluetooth_icon(icon: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let icon = unsafe { icon.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(pages::bluetooth_icon(icon)) }
}

/// Gives the label of the empty list of paired devices.
#[no_mangle]
pub extern "C" fn es_bluetooth_empty_label() -> Label {
    Shown::from(pages::bluetooth_empty()).into()
}

/// Gives what the window says after all devices were forgotten.
#[no_mangle]
pub extern "C" fn es_bluetooth_removed_label(is_done: bool) -> Label {
    Shown::from(pages::bluetooth_removed(is_done)).into()
}

/// The question of a choice of a device, with `%s` replaced by the name.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_device_question(
    template: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (template, name) = unsafe { (template.get(), name.get()) };
    let question = pages::device_question(template, name);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&question) }
}
