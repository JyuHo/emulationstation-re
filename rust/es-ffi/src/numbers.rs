//! Numbers read from a text.

use crate::text::Text;
use es_utils::numbers;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_to_integer(text: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { numbers::to_integer(text.get()) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_to_float(text: Text) -> f32 {
    // SAFETY: guaranteed by the caller
    unsafe { numbers::to_float(text.get()) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_to_double(text: Text) -> f64 {
    // SAFETY: guaranteed by the caller
    unsafe { numbers::to_double(text.get()) }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_from_hex(text: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    unsafe { numbers::from_hex(text.get()) }
}
