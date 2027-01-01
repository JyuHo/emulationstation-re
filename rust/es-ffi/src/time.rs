//! Dates and durations.

use crate::text::{append_to_vec, sink, Append, Text};
use es_utils::time::{self, Date, Duration, ElapsedUnit, Phrase, Texts};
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

type PhraseText = unsafe extern "C" fn(*mut c_void, u8, *mut c_void, Append);
type ElapsedText = unsafe extern "C" fn(*mut c_void, u8, u32, *mut c_void, Append);

/// `EsTimeTextOps` of `es_rust_time_util.h`.
#[repr(C)]
pub struct TimeTextOps {
    context: *mut c_void,
    phrase: Option<PhraseText>,
    elapsed: Option<ElapsedText>,
}

struct Sayer<'a> {
    ops: &'a TimeTextOps,
}

impl Texts for Sayer<'_> {
    fn phrase(&mut self, phrase: Phrase) -> Vec<u8> {
        let Some(callback) = self.ops.phrase else {
            return phrase.template().to_vec();
        };
        let mut out = Vec::new();
        // SAFETY: the callback accepts `out` and `append_to_vec`
        unsafe {
            callback(
                self.ops.context,
                phrase as u8,
                (&raw mut out).cast::<c_void>(),
                append_to_vec,
            );
        }
        out
    }

    fn elapsed(&mut self, unit: ElapsedUnit, count: u32) -> Vec<u8> {
        let Some(callback) = self.ops.elapsed else {
            return if count == 1 {
                unit.singular().to_vec()
            } else {
                unit.plural().to_vec()
            };
        };
        let mut out = Vec::new();
        // SAFETY: the callback accepts `out` and `append_to_vec`
        unsafe {
            callback(
                self.ops.context,
                unit as u8,
                count,
                (&raw mut out).cast::<c_void>(),
                append_to_vec,
            );
        }
        out
    }
}

/// The date format of the locale, or the default one when it is empty.
///
/// # Safety
/// `locale_format` is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_time_system_date_format(
    locale_format: Text,
    include_hours: bool,
    clock_mode_12: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let locale_format = unsafe { locale_format.get() };
    let format = time::system_date_format(locale_format, include_hours, clock_mode_12);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&format) }
}

/// # Safety
/// `ops` and its callbacks are valid for the call, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_time_seconds_to_string(
    seconds: i64,
    as_time: bool,
    ops: &TimeTextOps,
    out: *mut c_void,
    append: Append,
) {
    let mut texts = Sayer { ops };
    let text = time::seconds_to_string(seconds, as_time, &mut texts);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}

/// # Safety
/// `ops` and its callbacks are valid for the call, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_time_elapsed_since(
    now: i64,
    time: i64,
    ops: &TimeTextOps,
    out: *mut c_void,
    append: Append,
) {
    let mut texts = Sayer { ops };
    let text = time::elapsed_since(now, time, &mut texts);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&text) }
}
