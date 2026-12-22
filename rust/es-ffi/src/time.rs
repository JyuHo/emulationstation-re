//! Dates and durations.

use crate::text::{sink, Append, Text};
use es_utils::time::{self, Date, Duration};
use std::ffi::c_void;

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_date_parse(text: Text, format: Text) -> Date {
    // SAFETY: guaranteed by the caller
    unsafe { time::parse(text.get(), format.get()) }
}

/// # Safety
/// The format is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_date_format(
    date: Date,
    format: Text,
    out: *mut c_void,
    append: Append,
) {
    let mut text = Vec::with_capacity(32);
    // SAFETY: guaranteed by the caller
    unsafe {
        time::format(&date, format.get(), &mut text);
        sink(out, append)(&text);
    }
}

#[no_mangle]
pub extern "C" fn es_days_in_month(year: i32, month: i32) -> i32 {
    time::days_in_month(year, month)
}

#[no_mangle]
pub extern "C" fn es_days_in_year(year: i32) -> i32 {
    time::days_in_year(year)
}

#[no_mangle]
pub extern "C" fn es_duration(seconds: u32) -> Duration {
    seconds.into()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_duration_clock(seconds: i64, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(time::clock(seconds).as_bytes()) }
}
