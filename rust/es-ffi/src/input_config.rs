//! The dialog that configures the inputs of a controller.

use crate::text::{append_to_vec, Append, Text};
use es_utils::input_config::{self as dialog, Device, Dialog, Host, Input, OkResult, Wording};
use std::ffi::c_void;

/// `EsInputConfigInput` of `es_rust_input_config.h`.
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
        Input::new(
            input.device,
            input.kind,
            input.id,
            input.value,
            input.configured,
        )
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

/// `EsInputConfigDevice` of `es_rust_input_config.h`.
#[repr(C)]
#[derive(Clone, Copy)]
pub struct FfiDevice {
    id: i32,
    buttons: i32,
    axes: i32,
    hats: i32,
}

impl From<FfiDevice> for Device {
    fn from(device: FfiDevice) -> Self {
        Device {
            id: device.id,
            buttons: device.buttons,
            axes: device.axes,
            hats: device.hats,
        }
    }
}

/// `EsInputConfigTitle` of `es_rust_input_config.h`.
#[repr(u8)]
enum TitleKind {
    Keyboard,
    Cec,
    Gamepad,
}

/// `EsInputConfigDeviceTitle` of `es_rust_input_config.h`.
#[repr(C)]
pub struct DeviceTitleView {
    kind: TitleKind,
    number: i32,
}

#[no_mangle]
pub extern "C" fn es_input_config_device_title(device_id: i32) -> DeviceTitleView {
    match dialog::device_title(device_id) {
        dialog::DeviceTitle::Keyboard => DeviceTitleView {
            kind: TitleKind::Keyboard,
            number: 0,
        },
        dialog::DeviceTitle::Cec => DeviceTitleView {
            kind: TitleKind::Cec,
            number: 0,
        },
        dialog::DeviceTitle::Gamepad(number) => DeviceTitleView {
            kind: TitleKind::Gamepad,
            number,
        },
    }
}

#[no_mangle]
pub extern "C" fn es_input_config_dialog_size(
    full_screen: bool,
    screen_width: i32,
    screen_height: i32,
) -> dialog::DialogSize {
    dialog::dialog_size(full_screen, screen_width, screen_height)
}

#[no_mangle]
pub extern "C" fn es_input_config_dialog_rows(
    title: f32,
    subtitle1: f32,
    subtitle2: f32,
    buttons: f32,
    height: f32,
    row_height: f32,
) -> dialog::DialogRows {
    dialog::dialog_rows(title, subtitle1, subtitle2, buttons, height, row_height)
}

/// `EsInputConfigRow` of `es_rust_input_config.h`.
#[repr(C)]
pub struct Row {
    name: Text,
    display: Text,
    icon: Text,
    skippable: bool,
}

type AddRow = unsafe extern "C" fn(*mut c_void, &Row);

/// # Safety
/// `config` is valid, `add` accepts `out`, and the callback copies the texts before returning.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_rows(
    config: &Dialog,
    out: *mut c_void,
    add: Option<AddRow>,
) {
    let Some(add) = add else {
        return;
    };
    for row in config.rows() {
        let view = Row {
            name: row.name.as_bytes().into(),
            display: row.display.as_bytes().into(),
            icon: row.icon.as_bytes().into(),
            skippable: row.skippable,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) };
    }
}

/// `EsInputConfigHost` of `es_rust_input_config.h`.
#[repr(C)]
pub struct HostView {
    context: *mut c_void,
    mapped_any: Option<unsafe extern "C" fn(*mut c_void, *const FfiInput) -> bool>,
    is_mapped_to: Option<unsafe extern "C" fn(*mut c_void, Text, *const FfiInput) -> bool>,
    map_input: Option<unsafe extern "C" fn(*mut c_void, Text, *const FfiInput)>,
    unmap_input: Option<unsafe extern "C" fn(*mut c_void, Text)>,
    get_input: Option<unsafe extern "C" fn(*mut c_void, Text, *mut FfiInput) -> bool>,
    clear: Option<unsafe extern "C" fn(*mut c_void)>,
}

struct HostAdapter<'a> {
    view: &'a HostView,
}

impl Host for HostAdapter<'_> {
    fn mapped_any(&mut self, input: Input) -> bool {
        let input = FfiInput::from(input);
        self.view.mapped_any.is_some_and(|mapped_any| {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { mapped_any(self.view.context, &input) }
        })
    }

    fn is_mapped_to(&mut self, name: &[u8], input: Input) -> bool {
        let input = FfiInput::from(input);
        self.view.is_mapped_to.is_some_and(|is_mapped_to| {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { is_mapped_to(self.view.context, name.into(), &input) }
        })
    }

    fn map_input(&mut self, name: &[u8], input: Input) {
        let input = FfiInput::from(input);
        if let Some(map_input) = self.view.map_input {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { map_input(self.view.context, name.into(), &input) };
        }
    }

    fn unmap_input(&mut self, name: &[u8]) {
        if let Some(unmap_input) = self.view.unmap_input {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { unmap_input(self.view.context, name.into()) };
        }
    }

    fn get_input(&mut self, name: &[u8], input: &mut Input) -> bool {
        let mut found = FfiInput::from(*input);
        let is_found = self.view.get_input.is_some_and(|get_input| {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { get_input(self.view.context, name.into(), &mut found) }
        });
        if is_found {
            *input = Input::from(found);
        }
        is_found
    }

    fn clear(&mut self) {
        if let Some(clear) = self.view.clear {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { clear(self.view.context) };
        }
    }
}

/// `EsInputConfigText` of `es_rust_input_config.h`.
#[repr(u8)]
enum TextKind {
    Press,
    NotDefined,
    AlreadyTaken,
    Assigned,
    HoldFor,
}

type Say = unsafe extern "C" fn(*mut c_void, TextKind, i32, *const FfiInput, *mut c_void, Append);

/// `EsInputConfigTexts` of `es_rust_input_config.h`.
#[repr(C)]
pub struct Texts {
    context: *mut c_void,
    say: Option<Say>,
}

fn wording(texts: &Texts, wording: Wording) -> Vec<u8> {
    let (kind, seconds, input) = match wording {
        Wording::Press => (TextKind::Press, 0, None),
        Wording::NotDefined => (TextKind::NotDefined, 0, None),
        Wording::AlreadyTaken => (TextKind::AlreadyTaken, 0, None),
        Wording::Assigned(input) => (TextKind::Assigned, 0, Some(FfiInput::from(input))),
        Wording::HoldFor(seconds) => (TextKind::HoldFor, seconds, None),
    };
    let input = input
        .as_ref()
        .map_or(std::ptr::null(), |input| input as *const FfiInput);
    let mut out = Vec::new();
    if let Some(say) = texts.say {
        // SAFETY: the caller gives the callback and the context; `append_to_vec` accepts `out`
        unsafe {
            say(
                texts.context,
                kind,
                seconds,
                input,
                (&mut out as *mut Vec<u8>).cast(),
                append_to_vec,
            )
        };
    }
    out
}

/// `EsInputConfigRowChange` of `es_rust_input_config.h`.
#[repr(C)]
pub struct RowChange {
    row: usize,
    text: Text,
    color: u32,
}

type AddChange = unsafe extern "C" fn(*mut c_void, &RowChange);

/// `EsInputConfigChanges` of `es_rust_input_config.h`.
#[repr(C)]
pub struct Changes {
    out: *mut c_void,
    add: Option<AddChange>,
}

impl Changes {
    fn send(&self, texts: &Texts, changes: &[dialog::Change]) {
        let Some(add) = self.add else {
            return;
        };
        for change in changes {
            let words = wording(texts, change.state.wording());
            let row_change = RowChange {
                row: change.row,
                text: words.as_slice().into(),
                color: change.color,
            };
            // SAFETY: the caller gives `out` and a callback that copies the text before returning
            unsafe { add(self.out, &row_change) };
        }
    }
}

/// `EsInputConfigList` of `es_rust_input_config.h`.
#[repr(C)]
pub struct List {
    context: *mut c_void,
    stop_scrolling: Option<unsafe extern "C" fn(*mut c_void)>,
    move_cursor: Option<unsafe extern "C" fn(*mut c_void) -> i32>,
}

impl List {
    fn stop_scrolling(&self) {
        if let Some(stop_scrolling) = self.stop_scrolling {
            // SAFETY: guaranteed by the caller for the time of the call
            unsafe { stop_scrolling(self.context) };
        }
    }

    fn move_next(&self) -> Option<usize> {
        let move_cursor = self.move_cursor?;
        // SAFETY: guaranteed by the caller for the time of the call
        let row = unsafe { move_cursor(self.context) };
        usize::try_from(row).ok()
    }
}

/// `EsInputConfigCallbacks` of `es_rust_input_config.h`.
#[repr(C)]
pub struct Callbacks {
    host: *const HostView,
    list: *const List,
    texts: *const Texts,
    changes: *const Changes,
}

struct Parts<'a> {
    host: HostAdapter<'a>,
    list: &'a List,
    texts: &'a Texts,
    changes: &'a Changes,
}

/// # Safety
/// The pointers of `callbacks` are valid for the time of the call.
unsafe fn parts(callbacks: &Callbacks) -> Parts<'_> {
    // SAFETY: guaranteed by the caller
    let host = unsafe { &*callbacks.host };
    // SAFETY: guaranteed by the caller
    let list = unsafe { &*callbacks.list };
    // SAFETY: guaranteed by the caller
    let texts = unsafe { &*callbacks.texts };
    // SAFETY: guaranteed by the caller
    let changes = unsafe { &*callbacks.changes };
    Parts {
        host: HostAdapter { view: host },
        list,
        texts,
        changes,
    }
}

/// # Safety
/// The host is valid for the time of the call.
unsafe fn host_view<'a>(host: *const HostView) -> HostAdapter<'a> {
    // SAFETY: guaranteed by the caller
    HostAdapter {
        // SAFETY: guaranteed by the caller
        view: unsafe { &*host },
    }
}

/// Builds the dialog of a device.
///
/// # Safety
/// `ok_button` and `host` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_new(
    device: FfiDevice,
    inverted: bool,
    ok_button: Text,
    reconfigure_all: bool,
    host: *const HostView,
) -> *mut Dialog {
    // SAFETY: guaranteed by the caller
    let ok_button = unsafe { ok_button.get() };
    // SAFETY: guaranteed by the caller
    let mut host = unsafe { host_view(host) };
    let dialog = Dialog::new(
        dialog::rows(device.into(), inverted),
        ok_button,
        reconfigure_all,
        &mut host,
    );
    Box::into_raw(Box::new(dialog))
}

/// # Safety
/// `config` comes from `es_input_config_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_free(config: *mut Dialog) {
    if !config.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(config) });
    }
}

/// Gives the initial texts of all rows.
///
/// # Safety
/// The text callbacks and `changes` are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_initial(
    config: &Dialog,
    theme_color: u32,
    texts: &Texts,
    changes: &Changes,
) {
    changes.send(texts, &config.initial_changes(theme_color));
}

#[no_mangle]
pub extern "C" fn es_input_config_status(config: &Dialog) -> StatusView {
    let status = config.status();
    StatusView {
        configuring_row: status.configuring_row,
        configuring_all: status.configuring_all,
        holding_input: status.holding_input,
        held_input: FfiInput::from(status.held_input),
        held_time: status.held_time,
        held_input_id: status.held_input_id,
        all_inputs_count: status.all_inputs_count,
    }
}

/// `EsInputConfigStatus` of `es_rust_input_config.h`.
#[repr(C)]
pub struct StatusView {
    configuring_row: bool,
    configuring_all: bool,
    holding_input: bool,
    held_input: FfiInput,
    held_time: i32,
    held_input_id: usize,
    all_inputs_count: usize,
}

/// `EsInputConfigInputResult` of `es_rust_input_config.h`.
#[repr(C)]
pub struct InputResult {
    handled: bool,
    stop_scrolling: bool,
    move_grid_cursor: bool,
    has_assigned: bool,
    assigned_row: usize,
    assigned_input: FfiInput,
}

/// # Safety
/// `config`, `input` and the callbacks are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_input(
    config: &mut Dialog,
    row: usize,
    from_target: bool,
    input: &FfiInput,
    callbacks: &Callbacks,
) -> InputResult {
    // SAFETY: guaranteed by the caller
    let mut parts = unsafe { parts(callbacks) };
    let input = Input::from(*input);
    let move_list = parts.list;
    let mut move_next = || move_list.move_next();
    let result = config.input(row, from_target, input, &mut parts.host, &mut move_next);

    if result.stop_scrolling {
        parts.list.stop_scrolling();
    }
    parts.changes.send(parts.texts, &result.changes);

    let (has_assigned, assigned_row, assigned_input) = match result.assigned {
        Some(assigned) => (true, assigned.row, FfiInput::from(assigned.input)),
        None => (false, 0, FfiInput::from(Input::default())),
    };
    InputResult {
        handled: result.handled,
        stop_scrolling: result.stop_scrolling,
        move_grid_cursor: result.move_grid_cursor,
        has_assigned,
        assigned_row,
        assigned_input,
    }
}

/// `EsInputConfigUpdateResult` of `es_rust_input_config.h`.
#[repr(C)]
pub struct UpdateResult {
    move_grid_cursor: bool,
}

/// # Safety
/// `config` and the callbacks are valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_update(
    config: &mut Dialog,
    delta: i32,
    theme_color: u32,
    callbacks: &Callbacks,
) -> UpdateResult {
    // SAFETY: guaranteed by the caller
    let mut parts = unsafe { parts(callbacks) };
    let move_list = parts.list;
    let mut move_next = || move_list.move_next();
    let result = config.update(delta, theme_color, &mut parts.host, &mut move_next);
    parts.changes.send(parts.texts, &result.changes);
    UpdateResult {
        move_grid_cursor: result.move_grid_cursor,
    }
}

/// `EsInputConfigOk` of `es_rust_input_config.h`.
#[repr(u8)]
pub enum OkView {
    Save,
    AskForHotkey,
}

/// # Safety
/// `host` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_ok(config: &Dialog, host: *const HostView) -> OkView {
    // SAFETY: guaranteed by the caller
    let mut host = unsafe { host_view(host) };
    match config.ok(&mut host) {
        OkResult::Save => OkView::Save,
        OkResult::AskForHotkey => OkView::AskForHotkey,
    }
}

/// # Safety
/// `host` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_use_select(config: &mut Dialog, host: *const HostView) {
    // SAFETY: guaranteed by the caller
    let mut host = unsafe { host_view(host) };
    config.use_select_as_hotkey(&mut host);
}

/// # Safety
/// `host` is valid during the call.
#[no_mangle]
pub unsafe extern "C" fn es_input_config_disable_hotkey(
    config: &mut Dialog,
    host: *const HostView,
) {
    // SAFETY: guaranteed by the caller
    let mut host = unsafe { host_view(host) };
    config.disable_hotkey(&mut host);
}
