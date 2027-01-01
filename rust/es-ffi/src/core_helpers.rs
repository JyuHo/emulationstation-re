//! The pure helpers of es-core that C++ still calls: texts, vectors, identifiers, loose JSON values,
//! XML booleans and the date of a ZIP entry.

use crate::text::{sink, Append, Text, Texts};
use es_utils::core_helpers::{self, DosTimeFields};
use es_utils::json::Json;
use std::ffi::c_void;

/// Eight uppercase hexadecimal digits.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_hex_string(color: u32, out: *mut c_void, append: Append) {
    let text = core_helpers::hex_string(color);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text.as_bytes()) };
}

/// The texts joined by the separator, without one before the first text that is not empty.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_join_texts(
    items: Texts,
    separator: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (items, separator) = unsafe { (items.get(), separator.get()) };
    let joined = core_helpers::join(&items, separator);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&joined) };
}

/// The texts sorted in byte order, then joined by commas.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_vector_to_comma_string(
    items: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let items = unsafe { items.get() };
    let joined = core_helpers::vector_to_comma_string(&items);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&joined) };
}

/// The parts of a text between its commas, each given by one call to `append`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_comma_string_to_vector(
    text: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let text = unsafe { text.get() };
    // SAFETY: guaranteed by the caller
    let mut give = unsafe { sink(out, append) };
    for part in core_helpers::comma_string_to_vector(text) {
        give(&part);
    }
}

/// The texts sorted in byte order, each given by one call to `append`.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_sort_texts(items: Texts, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let items = unsafe { items.get() };
    // SAFETY: guaranteed by the caller
    let mut give = unsafe { sink(out, append) };
    for item in core_helpers::sort_texts(&items) {
        give(item);
    }
}

#[no_mangle]
pub extern "C" fn es_core_vector2_round(vector: &[f32; 2], out: &mut [f32; 2]) {
    *out = core_helpers::vector2_round(*vector);
}

#[no_mangle]
pub extern "C" fn es_core_vector2_lerp(
    start: &[f32; 2],
    end: &[f32; 2],
    fraction: f32,
    out: &mut [f32; 2],
) {
    *out = core_helpers::vector2_lerp(*start, *end, fraction);
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_vector2_parse(text: Text, out: &mut [f32; 2]) {
    // SAFETY: guaranteed by the caller
    *out = core_helpers::vector2_parse(unsafe { text.get() });
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_vector2_to_string(
    vector: &[f32; 2],
    out: *mut c_void,
    append: Append,
) {
    let text = core_helpers::vector2_to_string(*vector);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(text.as_bytes()) };
}

/// # Safety
/// The pointers are valid and distinct.
#[no_mangle]
pub unsafe extern "C" fn es_core_vector3_round(x: &mut f32, y: &mut f32, z: &mut f32) {
    let [rx, ry, rz] = core_helpers::vector3_round([*x, *y, *z]);
    (*x, *y, *z) = (rx, ry, rz);
}

/// # Safety
/// The pointers are valid and distinct.
#[no_mangle]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn es_core_vector3_lerp(
    start_x: f32,
    start_y: f32,
    start_z: f32,
    end_x: f32,
    end_y: f32,
    end_z: f32,
    fraction: f32,
    x: &mut f32,
    y: &mut f32,
    z: &mut f32,
) {
    let [rx, ry, rz] =
        core_helpers::vector3_lerp([start_x, start_y, start_z], [end_x, end_y, end_z], fraction);
    (*x, *y, *z) = (rx, ry, rz);
}

/// # Safety
/// The pointers are valid and distinct.
#[no_mangle]
pub unsafe extern "C" fn es_core_vector4_round(x: &mut f32, y: &mut f32, z: &mut f32, w: &mut f32) {
    let [rx, ry, rz, rw] = core_helpers::vector4_round([*x, *y, *z, *w]);
    (*x, *y, *z, *w) = (rx, ry, rz, rw);
}

/// # Safety
/// The pointers are valid and distinct.
#[no_mangle]
#[allow(clippy::too_many_arguments)]
pub unsafe extern "C" fn es_core_vector4_lerp(
    start_x: f32,
    start_y: f32,
    start_z: f32,
    start_w: f32,
    end_x: f32,
    end_y: f32,
    end_z: f32,
    end_w: f32,
    fraction: f32,
    x: &mut f32,
    y: &mut f32,
    z: &mut f32,
    w: &mut f32,
) {
    let [rx, ry, rz, rw] = core_helpers::vector4_lerp(
        [start_x, start_y, start_z, start_w],
        [end_x, end_y, end_z, end_w],
        fraction,
    );
    (*x, *y, *z, *w) = (rx, ry, rz, rw);
}

/// # Safety
/// The pointers are valid and distinct.
#[no_mangle]
pub unsafe extern "C" fn es_core_vector4_scale_vector2(
    x: &mut f32,
    y: &mut f32,
    z: &mut f32,
    w: &mut f32,
    other_x: f32,
    other_y: f32,
) {
    let [rx, ry, rz, rw] =
        core_helpers::vector4_scale_vector2([*x, *y, *z, *w], [other_x, other_y]);
    (*x, *y, *z, *w) = (rx, ry, rz, rw);
}

/// A random version 4 UUID, 36 lowercase hexadecimal characters.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_generate_uuid(out: *mut c_void, append: Append) {
    let uuid = core_helpers::generate_uuid();
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&uuid) };
}

/// The version 4 UUID of these 16 bytes, with the version and variant bits set.
///
/// # Safety
/// `bytes` is 16 valid bytes, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_format_uuid(bytes: &[u8; 16], out: *mut c_void, append: Append) {
    let uuid = core_helpers::format_uuid(*bytes);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&uuid) };
}

#[no_mangle]
pub extern "C" fn es_core_json_small_integer(json: Option<&Json>, node: usize) -> i32 {
    core_helpers::small_integer(json.map(|json| json.value(node)))
}

#[no_mangle]
pub extern "C" fn es_core_json_loose_integer(json: Option<&Json>, node: usize) -> i32 {
    core_helpers::loose_integer(json.map(|json| json.value(node)))
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_core_json_loose_text(
    json: Option<&Json>,
    node: usize,
    out: *mut c_void,
    append: Append,
) {
    let text = core_helpers::loose_text(json.map(|json| json.value(node)));
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) };
}

/// Whether the first byte is 1, t, T, y or Y.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_core_xml_boolean(value: Text) -> bool {
    // SAFETY: guaranteed by the caller
    core_helpers::xml_boolean(unsafe { value.get() })
}

#[no_mangle]
pub extern "C" fn es_core_dos_time_fields(date: u16, time: u16) -> DosTimeFields {
    core_helpers::dos_time_fields(date, time)
}
