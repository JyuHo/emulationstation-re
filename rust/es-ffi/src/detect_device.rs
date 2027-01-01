//! The dialog that detects a controller.

use crate::text::{append_to_vec, Append, ByValue, Text};
use es_utils::detect_device::{self, DetectDevice, Input, Message};
use std::ffi::c_void;

/// `EsDetectText` of `es_rust_detect_device.h`.
#[repr(u8)]
enum TextKind {
    Welcome,
    ConfigureInput,
    NoGamepads,
    GamepadCount,
    HoldButton,
    PressEscape,
    PressEscapeOrHotkey,
}

/// `EsDetectSay` of `es_rust_detect_device.h`.
type Say = unsafe extern "C" fn(*mut c_void, TextKind, i32, *mut c_void, Append);

/// `EsDetectTexts` of `es_rust_detect_device.h`.
#[repr(C)]
pub struct Texts {
    context: *mut c_void,
    say: Option<Say>,
}

struct Sayer<'a> {
    texts: &'a Texts,
}

impl Sayer<'_> {
    fn say(&mut self, message: Message) -> Vec<u8> {
        let (kind, count) = match message {
            Message::Welcome => (TextKind::Welcome, 0),
            Message::ConfigureInput => (TextKind::ConfigureInput, 0),
            Message::NoGamepads => (TextKind::NoGamepads, 0),
            Message::GamepadCount(count) => (TextKind::GamepadCount, count),
            Message::HoldButton => (TextKind::HoldButton, 0),
            Message::PressEscape => (TextKind::PressEscape, 0),
            Message::PressEscapeOrHotkey => (TextKind::PressEscapeOrHotkey, 0),
        };
        let mut out = Vec::new();
        if let Some(say) = self.texts.say {
            // SAFETY: the caller gives a valid callback and context, and `append_to_vec` accepts `out`
            unsafe {
                say(
                    self.texts.context,
                    kind,
                    count,
                    (&mut out as *mut Vec<u8>).cast(),
                    append_to_vec,
                )
            };
        }
        out
    }
}

fn give(text: &[u8], out: *mut c_void, append: Option<Append>) {
    if let Some(append) = append.filter(|_| !text.is_empty()) {
        // SAFETY: the caller gives `out` and a function that accepts it
        unsafe { append(out, text.as_ptr(), text.len()) };
    }
}

/// `EsDetectPart` of `es_rust_detect_device.h`.
#[repr(u8)]
#[allow(dead_code)] // constructed by C++
pub enum Part {
    Title,
    DeviceInfo,
    HoldMessage,
    CancelMessage,
}

#[no_mangle]
pub extern "C" fn es_detect_device_new(first_run: bool) -> *mut DetectDevice {
    Box::into_raw(Box::new(DetectDevice::new(first_run)))
}

/// # Safety
/// `device` comes from `es_detect_device_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_detect_device_free(device: *mut DetectDevice) {
    if !device.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(device) });
    }
}

/// Gives one of the texts of the window. The text comes from `texts`.
///
/// # Safety
/// `device`, `texts`, `out` and `append` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_detect_device_text(
    device: &DetectDevice,
    ByValue(part): ByValue<Part>,
    num_gamepads: i32,
    texts: &Texts,
    out: *mut c_void,
    append: Option<Append>,
) {
    let mut sayer = Sayer { texts };
    let mut say = |message| sayer.say(message);
    let text = match part {
        Part::Title => detect_device::title(device.first_run(), &mut say),
        Part::DeviceInfo => detect_device::device_info(num_gamepads, &mut say),
        Part::HoldMessage => detect_device::hold_message(&mut say),
        Part::CancelMessage => detect_device::cancel_message(device.first_run(), &mut say),
    };
    give(&text, out, append);
}

#[no_mangle]
pub extern "C" fn es_detect_device_is_holding(device: &DetectDevice) -> bool {
    device.is_holding()
}

/// `EsDetectInput` of `es_rust_detect_device.h`.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct FfiInput {
    device: i32,
    kind: i32,
    id: i32,
    value: i32,
    is_hotkey: bool,
}

/// `EsDetectInputResult` of `es_rust_detect_device.h`.
#[repr(C)]
pub struct InputResult {
    handled: bool,
    canceled: bool,
    text_changed: bool,
}

/// # Safety
/// `device` is valid, `device_name` points to its bytes, and `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_detect_device_input(
    device: &mut DetectDevice,
    config: u64,
    device_name: Text,
    input: FfiInput,
    text_out: *mut c_void,
    append: Option<Append>,
) -> InputResult {
    // SAFETY: guaranteed by the caller
    let device_name = unsafe { device_name.get() };
    let pad_input = Input {
        device: input.device,
        kind: input.kind,
        id: input.id,
        value: input.value,
    };
    let result = device.input(config, device_name, pad_input, input.is_hotkey);
    if result.text_changed {
        give(device.held_text(), text_out, append);
    }
    InputResult {
        handled: result.handled,
        canceled: result.canceled,
        text_changed: result.text_changed,
    }
}

/// `EsDetectUpdate` of `es_rust_detect_device.h`.
#[repr(C)]
pub struct Update {
    holding: bool,
    early_done: bool,
    start_config: bool,
    color: u32,
    config: u64,
}

#[no_mangle]
pub extern "C" fn es_detect_device_update(
    device: &mut DetectDevice,
    delta: i32,
    config_exists: bool,
    configured_devices: i32,
) -> Update {
    let update = device.update(delta, config_exists, configured_devices);
    Update {
        holding: update.holding,
        early_done: update.early_done,
        start_config: update.start_config,
        color: update.color.unwrap_or(0),
        config: update.config.unwrap_or(0),
    }
}

#[no_mangle]
pub extern "C" fn es_detect_device_dialog_size(
    full_screen: bool,
    screen_width: i32,
    screen_height: i32,
) -> detect_device::DialogSize {
    detect_device::dialog_size(full_screen, screen_width, screen_height)
}

#[no_mangle]
pub extern "C" fn es_detect_device_dialog_rows(
    title: f32,
    message1: f32,
    message2: f32,
) -> detect_device::DialogRows {
    detect_device::dialog_rows(title, message1, message2)
}
