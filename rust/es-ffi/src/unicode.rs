//! Characters of a text, and cursors that move from one to the next.

use crate::text::{sink, Append, Text};
use es_utils::unicode;
use std::ffi::c_void;

/// # Safety
/// The text is valid, and `cursor` points to a number.
#[no_mangle]
pub unsafe extern "C" fn es_text_code(text: Text, cursor: *mut usize) -> u32 {
    // SAFETY: guaranteed by the caller
    unsafe {
        let (code, next) = unicode::code_at(text.get(), *cursor);
        *cursor = next;
        code
    }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_code_text(code: u32, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unicode::write_code(code, unsafe { sink(out, append) });
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_move_cursor(text: Text, cursor: usize, amount: i32) -> usize {
    // SAFETY: guaranteed by the caller
    unicode::move_cursor(unsafe { text.get() }, cursor, amount)
}
