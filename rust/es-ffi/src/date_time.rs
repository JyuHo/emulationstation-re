//! The date and time components.

use crate::text::{append_to_vec, Append, Text};
use es_utils::date_time::{
    Action, DateTimeComponent, DateTimeEditComponent, DisplayMode, Host, InputResult, LocalDate,
};
use es_utils::time::Date;
use std::ffi::c_void;

/// `EsDateTimeFields` of `es_rust_date_time.h`.
#[repr(C)]
#[derive(Default)]
pub struct DateTimeFields {
    year: i32,
    month: i32,
    day: i32,
    hour: i32,
    minute: i32,
    second: i32,
    is_dst: i32,
}

impl From<LocalDate> for DateTimeFields {
    fn from(local: LocalDate) -> Self {
        Self {
            year: local.date.year,
            month: local.date.month,
            day: local.date.day,
            hour: local.date.hour,
            minute: local.date.minute,
            second: local.date.second,
            is_dst: local.is_dst,
        }
    }
}

impl DateTimeFields {
    fn into_local(self) -> LocalDate {
        LocalDate {
            date: Date {
                year: self.year,
                month: self.month,
                day: self.day,
                hour: self.hour,
                minute: self.minute,
                second: self.second,
            },
            is_dst: self.is_dst,
        }
    }
}

/// `EsDateTimeSize` of `es_rust_date_time.h`.
#[repr(C)]
pub struct DateTimeSize {
    width: f32,
    height: f32,
}

/// `EsDateTimeOps` of `es_rust_date_time.h`.
#[repr(C)]
pub struct DateTimeOps {
    context: *mut c_void,
    now: Option<unsafe extern "C" fn(*mut c_void) -> i64>,
    to_time: Option<unsafe extern "C" fn(*mut c_void, DateTimeFields) -> i64>,
    from_time: Option<unsafe extern "C" fn(*mut c_void, i64, *mut DateTimeFields)>,
    system_date_format: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    elapsed: Option<unsafe extern "C" fn(*mut c_void, i64, *mut c_void, Append)>,
    unknown: Option<unsafe extern "C" fn(*mut c_void, *mut c_void, Append)>,
    measure: Option<unsafe extern "C" fn(*mut c_void, Text) -> DateTimeSize>,
}

type TextCallback = unsafe extern "C" fn(*mut c_void, *mut c_void, Append);

unsafe fn collect_text(callback: Option<TextCallback>, context: *mut c_void) -> Vec<u8> {
    let mut text = Vec::new();
    if let Some(callback) = callback {
        // SAFETY: the caller guarantees that the callback accepts `out` and `append`
        unsafe {
            callback(
                context,
                (&mut text as *mut Vec<u8>).cast::<c_void>(),
                append_to_vec,
            );
        }
    }
    text
}

struct Callbacks<'a> {
    ops: &'a DateTimeOps,
}

impl Host for Callbacks<'_> {
    fn now(&self) -> i64 {
        let ops = self.ops;
        ops.now.map_or(0, |now| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { now(ops.context) }
        })
    }

    fn to_time(&self, local: LocalDate) -> i64 {
        let ops = self.ops;
        let fields = DateTimeFields::from(local);
        ops.to_time.map_or(-1, |to_time| {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { to_time(ops.context, fields) }
        })
    }

    fn local_time(&self, time: i64) -> LocalDate {
        let ops = self.ops;
        let mut fields = DateTimeFields::default();
        if let Some(from_time) = ops.from_time {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe { from_time(ops.context, time, &mut fields) };
        } else {
            fields.day = 1;
            fields.is_dst = -1;
        }
        fields.into_local()
    }

    fn system_date_format(&self) -> Vec<u8> {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { collect_text(self.ops.system_date_format, self.ops.context) }
    }

    fn elapsed(&self, time: i64) -> Vec<u8> {
        let ops = self.ops;
        let mut text = Vec::new();
        if let Some(elapsed) = ops.elapsed {
            // SAFETY: guaranteed by the caller of the FFI function
            unsafe {
                elapsed(
                    ops.context,
                    time,
                    (&mut text as *mut Vec<u8>).cast::<c_void>(),
                    append_to_vec,
                );
            }
        }
        text
    }

    fn unknown(&self) -> Vec<u8> {
        // SAFETY: guaranteed by the caller of the FFI function
        unsafe { collect_text(self.ops.unknown, self.ops.context) }
    }

    fn measure(&self, text: &[u8]) -> [f32; 2] {
        let ops = self.ops;
        ops.measure.map_or([0.0, 0.0], |measure| {
            // SAFETY: guaranteed by the caller of the FFI function
            let size = unsafe { measure(ops.context, text.into()) };
            [size.width, size.height]
        })
    }
}

unsafe fn give(bytes: &[u8], out: *mut c_void, append: Append) {
    if !bytes.is_empty() {
        // SAFETY: guaranteed by the caller
        unsafe { append(out, bytes.as_ptr(), bytes.len()) };
    }
}

/// Makes the state of a `DateTimeComponent`.
///
/// # Safety
/// `ops` and its callbacks are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_component_new(ops: &DateTimeOps) -> *mut DateTimeComponent {
    let host = Callbacks { ops };
    Box::into_raw(Box::new(DateTimeComponent::new(&host)))
}

/// # Safety
/// `state` comes from `es_date_time_component_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_component_free(state: *mut DateTimeComponent) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

/// Reads a value, as `DateTimeComponent::setValue` did.
///
/// # Safety
/// `state`, the text and `ops` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_component_set_value(
    state: &mut DateTimeComponent,
    value: Text,
    ops: &DateTimeOps,
) {
    // SAFETY: guaranteed by the caller
    let value = unsafe { value.get() };
    let host = Callbacks { ops };
    state.set_value(value, &host);
}

/// # Safety
/// `state`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_component_value(
    state: &DateTimeComponent,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give(state.value(), out, append) };
}

/// # Safety
/// `state` and the format are valid.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_component_set_format(
    state: &mut DateTimeComponent,
    format: Text,
) {
    // SAFETY: guaranteed by the caller
    let format = unsafe { format.get() };
    state.set_format(format);
}

#[no_mangle]
pub extern "C" fn es_date_time_component_set_display_relative(
    state: &mut DateTimeComponent,
    display_relative: bool,
) {
    state.set_display_relative(display_relative);
}

/// # Safety
/// `state`, `ops`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_component_text(
    state: &DateTimeComponent,
    ops: &DateTimeOps,
    out: *mut c_void,
    append: Append,
) {
    let host = Callbacks { ops };
    let text = state.display(&host);
    // SAFETY: guaranteed by the caller
    unsafe { give(&text, out, append) };
}

/// `EsDateTimeEditText` of `es_rust_date_time.h`.
#[repr(C)]
pub struct EditText {
    resized: bool,
    width: f32,
    height: f32,
}

/// `EsDateTimeEditInput` of `es_rust_date_time.h`.
#[repr(C)]
pub struct EditInput {
    handled: bool,
    update_text: bool,
}

#[no_mangle]
pub extern "C" fn es_date_time_edit_new() -> *mut DateTimeEditComponent {
    Box::into_raw(Box::new(DateTimeEditComponent::new()))
}

/// # Safety
/// `state` comes from `es_date_time_edit_new`, and is not used after this.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_free(state: *mut DateTimeEditComponent) {
    if !state.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(state) });
    }
}

/// # Safety
/// `state` and `ops` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_set_display_mode(
    state: &mut DateTimeEditComponent,
    mode: u8,
    ops: &DateTimeOps,
) {
    let host = Callbacks { ops };
    state.set_display_mode(DisplayMode::from_u8(mode), &host);
}

/// # Safety
/// `state`, the text and `ops` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_set_value(
    state: &mut DateTimeEditComponent,
    value: Text,
    ops: &DateTimeOps,
) {
    // SAFETY: guaranteed by the caller
    let value = unsafe { value.get() };
    let host = Callbacks { ops };
    state.set_value(value, &host);
}

/// # Safety
/// `state`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_value(
    state: &DateTimeEditComponent,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give(state.value(), out, append) };
}

#[no_mangle]
pub extern "C" fn es_date_time_edit_set_uppercase(
    state: &mut DateTimeEditComponent,
    uppercase: bool,
) {
    state.set_uppercase(uppercase);
}

#[no_mangle]
pub extern "C" fn es_date_time_edit_set_auto_size(
    state: &mut DateTimeEditComponent,
    auto_size: bool,
) {
    state.set_auto_size(auto_size);
}

#[no_mangle]
pub extern "C" fn es_date_time_edit_update(state: &mut DateTimeEditComponent, delta: i32) -> bool {
    state.update(delta)
}

/// # Safety
/// `state`, `ops`, `out` and `append` are valid.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_display(
    state: &DateTimeEditComponent,
    ops: &DateTimeOps,
    out: *mut c_void,
    append: Append,
) {
    let host = Callbacks { ops };
    let text = state.display(&host);
    // SAFETY: guaranteed by the caller
    unsafe { give(&text, out, append) };
}

/// Gives the text cache the new size and rebuilds the field boxes from the text that was built.
///
/// # Safety
/// `state`, the text, `ops` and `out` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_text_built(
    state: &mut DateTimeEditComponent,
    text: Text,
    width: f32,
    height: f32,
    ops: &DateTimeOps,
    out: &mut EditText,
) {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    let host = Callbacks { ops };
    let resized = state.text_built(text, width, height, &host);
    *out = EditText {
        resized: resized.is_some(),
        width: resized.map_or(0.0, |size| size[0]),
        height: resized.map_or(0.0, |size| size[1]),
    };
}

/// # Safety
/// `state`, `ops` and `out` are valid for the call.
#[no_mangle]
pub unsafe extern "C" fn es_date_time_edit_input(
    state: &mut DateTimeEditComponent,
    action: u8,
    ops: &DateTimeOps,
    out: &mut EditInput,
) {
    let host = Callbacks { ops };
    let result = match action {
        1 => state.input(Action::Ok, &host),
        2 => state.input(Action::Back, &host),
        3 => state.input(Action::Up, &host),
        4 => state.input(Action::Down, &host),
        5 => state.input(Action::Left, &host),
        6 => state.input(Action::Right, &host),
        _ => InputResult {
            handled: false,
            update_text: false,
        },
    };
    *out = EditInput {
        handled: result.handled,
        update_text: result.update_text,
    };
}

#[no_mangle]
pub extern "C" fn es_date_time_edit_box(state: &DateTimeEditComponent, out: &mut [f32; 4]) -> bool {
    match state.selected_box() {
        Some(found) => {
            *out = found;
            true
        }
        None => false,
    }
}
