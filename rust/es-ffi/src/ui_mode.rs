//! The UI mode of ES and its passkey.

use crate::bytes;
use crate::text::{append_to_vec, Append, Text};
use es_utils::ui_mode::{Host, Input, InputConfig, UiModeController};
use std::ffi::c_void;

/// `EsUIModeInput` of `es_rust_ui_mode.h`.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct FfiInput {
    device: i32,
    kind: i32,
    id: i32,
    value: i32,
    configured: bool,
}

impl From<FfiInput> for Input {
    fn from(input: FfiInput) -> Self {
        Input {
            device: input.device,
            kind: input.kind,
            id: input.id,
            value: input.value,
            configured: input.configured,
        }
    }
}

impl From<Input> for FfiInput {
    fn from(input: Input) -> Self {
        FfiInput {
            device: input.device,
            kind: input.kind,
            id: input.id,
            value: input.value,
            configured: input.configured,
        }
    }
}

/// `EsUIModeHost` of `es_rust_ui_mode.h`.
#[repr(C)]
pub struct UiModeHost {
    context: *mut c_void,
    pass_key: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    ui_mode: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    debug: unsafe extern "C" fn(*mut c_void) -> bool,
    force_kiosk: unsafe extern "C" fn(*mut c_void) -> bool,
    force_kid: unsafe extern "C" fn(*mut c_void) -> bool,
    load_empty_systems: unsafe extern "C" fn(*mut c_void) -> bool,
    set_ui_mode: unsafe extern "C" fn(*mut c_void, Text),
    save_file: unsafe extern "C" fn(*mut c_void),
    reload_and_go_to_start: unsafe extern "C" fn(*mut c_void),
    log_debug: unsafe extern "C" fn(*mut c_void, Text),
}

struct Callbacks<'a> {
    functions: &'a UiModeHost,
}

/// What C++ writes with an `Append`.
fn written(write: impl FnOnce(*mut c_void)) -> Vec<u8> {
    let mut out: Vec<u8> = Vec::new();
    write(std::ptr::from_mut(&mut out).cast());
    out
}

// SAFETY of the calls: the functions accept any text, and only use it before they return
impl Host for Callbacks<'_> {
    fn pass_key(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.pass_key)(functions.context, out, append_to_vec) })
    }

    fn ui_mode_setting(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.ui_mode)(functions.context, out, append_to_vec) })
    }

    fn debug(&self) -> bool {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.debug)(functions.context) }
    }

    fn force_kiosk(&self) -> bool {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.force_kiosk)(functions.context) }
    }

    fn force_kid(&self) -> bool {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.force_kid)(functions.context) }
    }

    fn load_empty_systems(&self) -> bool {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.load_empty_systems)(functions.context) }
    }

    fn set_ui_mode(&self, mode: &[u8]) {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.set_ui_mode)(functions.context, mode.into()) }
    }

    fn save_file(&self) {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.save_file)(functions.context) }
    }

    fn reload_and_go_to_start(&self) {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.reload_and_go_to_start)(functions.context) }
    }

    fn log_debug(&self, text: &[u8]) {
        let functions = self.functions;
        // SAFETY: see above
        unsafe { (functions.log_debug)(functions.context, text.into()) }
    }
}

/// `EsUIModeInputHost` of `es_rust_ui_mode.h`.
#[repr(C)]
pub struct InputHost {
    context: *mut c_void,
    is_mapped_like: unsafe extern "C" fn(*mut c_void, Text, *const FfiInput) -> bool,
    mapped_to: unsafe extern "C" fn(*mut c_void, *const FfiInput, *mut c_void, Append),
    device_name: unsafe extern "C" fn(*mut c_void, *mut c_void, Append),
    input_text: unsafe extern "C" fn(*mut c_void, *const FfiInput, *mut c_void, Append),
}

/// # Safety
/// `out` is a `Vec<Vec<u8>>`, and `data` points to `length` bytes.
unsafe extern "C" fn add_name(out: *mut c_void, data: *const u8, length: usize) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { &mut *out.cast::<Vec<Vec<u8>>>() };
    // SAFETY: guaranteed by the caller
    names.push(unsafe { bytes(data, length) }.to_vec());
}

struct InputCallbacks<'a> {
    functions: &'a InputHost,
}

// SAFETY of the calls: the functions accept any input and text, and only use them before returning
impl InputConfig for InputCallbacks<'_> {
    fn is_mapped_like(&self, name: &[u8], input: Input) -> bool {
        let functions = self.functions;
        let input = FfiInput::from(input);
        // SAFETY: see above
        unsafe { (functions.is_mapped_like)(functions.context, name.into(), &input) }
    }

    fn mapped_to(&self, input: Input) -> Vec<Vec<u8>> {
        let functions = self.functions;
        let input = FfiInput::from(input);
        let mut names: Vec<Vec<u8>> = Vec::new();
        // SAFETY: see above; `add_name` stores the texts in `names`
        unsafe {
            (functions.mapped_to)(
                functions.context,
                &input,
                std::ptr::from_mut(&mut names).cast(),
                add_name,
            );
        }
        names
    }

    fn device_name(&self) -> Vec<u8> {
        let functions = self.functions;
        // SAFETY: see above
        written(|out| unsafe { (functions.device_name)(functions.context, out, append_to_vec) })
    }

    fn input_text(&self, input: Input) -> Vec<u8> {
        let functions = self.functions;
        let input = FfiInput::from(input);
        // SAFETY: see above
        written(|out| unsafe {
            (functions.input_text)(functions.context, &input, out, append_to_vec)
        })
    }
}

/// Reads the passkey sequence and the current UI mode from the settings.
///
/// # Safety
/// `host` is valid, and its functions accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_new(host: &UiModeHost) -> *mut UiModeController {
    let callbacks = Callbacks { functions: host };
    Box::into_raw(Box::new(UiModeController::new(&callbacks)))
}

/// # Safety
/// `controller` comes from `es_ui_mode_controller_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_free(controller: *mut UiModeController) {
    if !controller.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(controller) });
    }
}

/// Reads one input for the passkey sequence. True when it completes it and unlocks the UI mode.
///
/// # Safety
/// `controller`, `host` and `config` are valid, and the functions of `host` and `config` accept their contexts.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_listen(
    controller: &UiModeController,
    host: &UiModeHost,
    config: &InputHost,
    input: FfiInput,
) -> bool {
    let callbacks = Callbacks { functions: host };
    let config = InputCallbacks { functions: config };
    controller.listen(&callbacks, &config, input.into())
}

/// A setting changed.
///
/// # Safety
/// `controller`, `host` and `name` are valid, and the functions of `host` accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_on_setting_changed(
    controller: &UiModeController,
    host: &UiModeHost,
    name: Text,
) {
    // SAFETY: guaranteed by the caller
    let name = unsafe { name.get() };
    let callbacks = Callbacks { functions: host };
    controller.on_setting_changed(&callbacks, name);
}

/// Checks for a change of the UI mode.
///
/// # Safety
/// `controller` and `host` are valid, and the functions of `host` accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_monitor(
    controller: &UiModeController,
    host: &UiModeHost,
) {
    let callbacks = Callbacks { functions: host };
    controller.monitor_ui_mode(&callbacks);
}

/// Whether the UI mode is full.
///
/// # Safety
/// `controller` and `host` are valid, and the functions of `host` accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_is_full(
    controller: &UiModeController,
    host: &UiModeHost,
) -> bool {
    let callbacks = Callbacks { functions: host };
    controller.is_ui_mode_full(&callbacks)
}

/// Whether the UI mode is kid.
///
/// # Safety
/// `controller` and `host` are valid, and the functions of `host` accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_is_kid(
    controller: &UiModeController,
    host: &UiModeHost,
) -> bool {
    let callbacks = Callbacks { functions: host };
    controller.is_ui_mode_kid(&callbacks)
}

/// Whether the UI mode is kiosk.
///
/// # Safety
/// `controller` and `host` are valid, and the functions of `host` accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_is_kiosk(
    controller: &UiModeController,
    host: &UiModeHost,
) -> bool {
    let callbacks = Callbacks { functions: host };
    controller.is_ui_mode_kiosk(&callbacks)
}

/// Whether empty systems are loaded.
///
/// # Safety
/// `controller` and `host` are valid, and the functions of `host` accept their context.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_load_empty_systems(
    controller: &UiModeController,
    host: &UiModeHost,
) -> bool {
    let callbacks = Callbacks { functions: host };
    controller.load_empty_systems(&callbacks)
}

/// Gives the current passkey as arrows and letters, separated by commas.
///
/// # Safety
/// `controller`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_formatted_pass_key(
    controller: &UiModeController,
    out: *mut c_void,
    append: Append,
) {
    let text = controller.formatted_pass_key();
    if !text.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append(out, text.as_ptr(), text.len()) };
    }
}

/// Gives the UI modes, in the order of the menu.
///
/// # Safety
/// `controller` and `add` are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_modes(
    controller: &UiModeController,
    out: *mut c_void,
    add: Append,
) {
    for mode in controller.ui_modes() {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, mode.as_ptr(), mode.len()) };
    }
}

/// Gives the UI mode that the controller keeps.
///
/// # Safety
/// `controller`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_controller_current_mode(
    controller: &UiModeController,
    out: *mut c_void,
    append: Append,
) {
    let mode = controller.current_ui_mode();
    if !mode.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append(out, mode.as_ptr(), mode.len()) };
    }
}

/// How many inputs of the passkey sequence were read correctly.
#[no_mangle]
pub extern "C" fn es_ui_mode_controller_pass_key_counter(controller: &UiModeController) -> usize {
    controller.pass_key_counter()
}
