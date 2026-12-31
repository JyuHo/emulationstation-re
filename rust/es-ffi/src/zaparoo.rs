//! The Zaparoo service: its health answer and the JSON-RPC request that writes a card.

use crate::text::{sink, Append, Text};
use es_utils::zaparoo;
use std::ffi::c_void;

/// Whether the health endpoint answered `OK`.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_zaparoo_health_answer(answer: Text) -> bool {
    // SAFETY: guaranteed by the caller
    zaparoo::health_answer(unsafe { answer.get() })
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_zaparoo_write_body(
    uuid: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (uuid, name) = unsafe { (uuid.get(), name.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&zaparoo::write_body(uuid, name)) }
}

/// The health endpoint address.
#[no_mangle]
pub extern "C" fn es_zaparoo_health_url() -> Text {
    zaparoo::HEALTH_URL.into()
}

/// The JSON-RPC endpoint address.
#[no_mangle]
pub extern "C" fn es_zaparoo_write_url() -> Text {
    zaparoo::WRITE_URL.into()
}

/// The header of the write request.
#[no_mangle]
pub extern "C" fn es_zaparoo_write_header() -> Text {
    zaparoo::WRITE_HEADER.into()
}
