//! The choices of the menus.

use crate::text::{sink, Append, Text, Texts};
use es_utils::menu_choices;
use std::ffi::c_void;

/// A part of the line.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_sound_id(line: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let line = unsafe { line.get() };
    menu_choices::sound_id(line).into()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_sound_name(line: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (line, mut out) = unsafe { (line.get(), sink(out, append)) };
    out(&menu_choices::sound_name(line));
}

/// # Safety
/// The lists are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_choices_left_out(
    all: Texts,
    kept: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (all, kept, mut out) = unsafe { (all.get(), kept.get(), sink(out, append)) };
    out(&menu_choices::left_out(&all, &kept));
}
