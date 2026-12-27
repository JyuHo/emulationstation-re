//! Comparisons that ignore the case.

use crate::text::Text;
use es_utils::compare;

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_compare_ignore_case(a: Text, b: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    unsafe { compare::compare_ignore_case(a.get(), b.get()) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_starts_with_ignore_case(text: Text, start: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { compare::starts_with_ignore_case(text.get(), start.get()) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_contains_ignore_case(text: Text, what: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { compare::contains_ignore_case(text.get(), what.get()) }
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_text_contains_pinyin(text: Text, what: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { compare::contains_pinyin(text.get(), what.get()) }
}
