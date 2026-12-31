//! What the scrapers share when they make a result: the date that the C++ time zone gives.

use crate::text::{append_to_vec, Append, Text};
use es_utils::scraper_result::DateHost as Host;
use std::ffi::c_void;

/// `EsScraperDateHost` of `es_rust.h`.
#[repr(C)]
pub struct DateHost {
    context: *mut c_void,
    date: unsafe extern "C" fn(*mut c_void, Text, Text, *mut c_void, Append, *mut bool),
}

impl Host for DateHost {
    fn date(&self, text: &[u8], format: &[u8]) -> (Vec<u8>, bool) {
        let mut out: Vec<u8> = Vec::new();
        let mut valid = false;
        // SAFETY: the callback accepts the context and copies into `out`
        unsafe {
            (self.date)(
                self.context,
                text.into(),
                format.into(),
                (&raw mut out).cast(),
                append_to_vec,
                &raw mut valid,
            )
        };
        (out, valid)
    }
}
