//! The settings of ES.

use crate::text::{sink, Append, Text};
use es_utils::settings::{self, Value};
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

#[derive(Clone, Copy)]
#[repr(u8)]
pub enum Kind {
    Bool,
    Int,
    Float,
    Text,
}

/// `number` is the value, but for a text.
#[repr(C)]
pub struct Setting {
    name: Text,
    text: Text,
    number: f64,
    kind: Kind,
}

/// Gives all the values of a file. False if it is not right: `append` receives why.
///
/// # Safety
/// The path is valid, `add` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_settings_read(
    file: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, setting: &Setting),
    error: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, mut error) = unsafe { (file.get(), sink(error, append)) };
    let values = match settings::read(Path::new(OsStr::from_bytes(path))) {
        Ok(values) => values,
        Err(text) => {
            error(text.as_bytes());
            return false;
        }
    };
    for (name, value) in &values {
        let (kind, number, text) = match value {
            Value::Bool(value) => (Kind::Bool, f64::from(*value), &b""[..]),
            Value::Int(value) => (Kind::Int, f64::from(*value), &b""[..]),
            Value::Float(value) => (Kind::Float, f64::from(*value), &b""[..]),
            Value::Text(value) => (Kind::Text, 0.0, &**value),
        };
        let setting = Setting {
            name: (&**name).into(),
            text: text.into(),
            number,
            kind,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &setting) }
    }
    true
}

/// False if the file cannot be written.
///
/// # Safety
/// The texts are valid, and `list` points to `count` settings.
#[no_mangle]
pub unsafe extern "C" fn es_settings_save(file: Text, list: *const Setting, count: usize) -> bool {
    // SAFETY: guaranteed by the caller
    let path = Path::new(OsStr::from_bytes(unsafe { file.get() }));
    let list = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(list, count) }
    };
    let values: Vec<_> = list
        .iter()
        .map(|setting| {
            // SAFETY: guaranteed by the caller
            let (name, text) = unsafe { (setting.name.get(), setting.text.get()) };
            let value = match setting.kind {
                Kind::Bool => Value::Bool(setting.number != 0.0),
                Kind::Int => Value::Int(setting.number as i32),
                Kind::Float => Value::Float(setting.number as f32),
                Kind::Text => Value::Text(text.into()),
            };
            (name, value)
        })
        .collect();
    settings::save(path, &values).is_ok()
}
