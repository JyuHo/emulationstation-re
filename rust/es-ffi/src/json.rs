//! JSON documents for C++. A value is named by its number in the document, and lives as long as the document.

use crate::text::{sink, Append, Text};
use es_utils::json::{Json, Value};
use std::ffi::c_void;

/// What a value is. A number has the first kind that can hold it.
#[repr(u8)]
pub enum Kind {
    Null,
    Bool,
    Integer,
    Large,
    Float,
    Text,
    Array,
    Object,
}

#[no_mangle]
pub extern "C" fn es_json_new() -> *mut Json {
    Box::into_raw(Box::default())
}

/// Gives null, and a sentence for the log, when the text is not right.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_json_parse(text: Text, error: &mut Text) -> *mut Json {
    // SAFETY: guaranteed by the caller
    match Json::parse(unsafe { text.get() }) {
        Ok(json) => Box::into_raw(Box::new(json)),
        Err(message) => {
            *error = message.as_bytes().into();
            std::ptr::null_mut()
        }
    }
}

/// # Safety
/// `json` comes from `es_json_new` or `es_json_parse` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_json_close(json: *mut Json) {
    if !json.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(json) });
    }
}

#[no_mangle]
pub extern "C" fn es_json_kind(json: &Json, node: usize) -> Kind {
    match json.value(node) {
        Value::Null => Kind::Null,
        Value::Bool(_) => Kind::Bool,
        Value::Integer(_) => Kind::Integer,
        Value::Large(_) => Kind::Large,
        Value::Float(_) => Kind::Float,
        Value::Text(_) => Kind::Text,
        Value::Array(_) => Kind::Array,
        Value::Object(_) => Kind::Object,
    }
}

/// The value of a boolean or of an integer, else 0
#[no_mangle]
pub extern "C" fn es_json_integer(json: &Json, node: usize) -> i64 {
    match json.value(node) {
        Value::Bool(value) => i64::from(*value),
        Value::Integer(value) => *value,
        _ => 0,
    }
}

/// The value of any number, else 0
#[no_mangle]
#[allow(clippy::cast_precision_loss)] // the caller wants a double
pub extern "C" fn es_json_float(json: &Json, node: usize) -> f64 {
    match json.value(node) {
        Value::Integer(value) => *value as f64,
        Value::Large(value) => *value as f64,
        Value::Float(value) => *value,
        _ => 0.0,
    }
}

/// The value of a text, else an empty one
#[no_mangle]
pub extern "C" fn es_json_text(json: &Json, node: usize) -> Text {
    match json.value(node) {
        Value::Text(text) => text[..].into(),
        _ => (&[][..]).into(),
    }
}

/// The key of a value of an object
#[no_mangle]
pub extern "C" fn es_json_name(json: &Json, node: usize) -> Text {
    json.name(node).into()
}

/// How many values an array or an object has
#[no_mangle]
pub extern "C" fn es_json_count(json: &Json, node: usize) -> usize {
    json.children(node).len()
}

/// The value at this place of an array or of an object, or 0
#[no_mangle]
pub extern "C" fn es_json_child(json: &Json, node: usize, index: usize) -> usize {
    json.children(node).get(index).copied().unwrap_or(0)
}

/// The value of an object with this key, or 0
///
/// # Safety
/// The name is valid.
#[no_mangle]
pub unsafe extern "C" fn es_json_find(json: &Json, node: usize, name: Text) -> usize {
    // SAFETY: guaranteed by the caller
    json.find(node, unsafe { name.get() }).unwrap_or(0)
}

/// # Safety
/// The name is valid.
#[no_mangle]
pub unsafe extern "C" fn es_json_get_or_add(json: &mut Json, node: usize, name: Text) -> usize {
    // SAFETY: guaranteed by the caller
    json.get_or_add(node, unsafe { name.get() })
}

#[no_mangle]
pub extern "C" fn es_json_push(json: &mut Json, node: usize) -> usize {
    json.push(node)
}

#[no_mangle]
pub extern "C" fn es_json_set_bool(json: &mut Json, node: usize, value: bool) {
    json.set(node, Value::Bool(value));
}

#[no_mangle]
pub extern "C" fn es_json_set_integer(json: &mut Json, node: usize, value: i64) {
    json.set(node, Value::Integer(value));
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_json_set_text(json: &mut Json, node: usize, text: Text) {
    // SAFETY: guaranteed by the caller
    json.set(node, Value::Text(unsafe { text.get() }.to_vec()));
}

#[no_mangle]
pub extern "C" fn es_json_set_array(json: &mut Json, node: usize) {
    json.set(node, Value::Array(Vec::new()));
}

#[no_mangle]
pub extern "C" fn es_json_set_object(json: &mut Json, node: usize) {
    json.set(node, Value::Object(Vec::new()));
}

/// On one line when `indent` is negative.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_json_to_text(
    json: &Json,
    node: usize,
    indent: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&json.to_text(node, usize::try_from(indent).ok())) }
}
