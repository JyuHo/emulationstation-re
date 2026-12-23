//! The EEPROM of the Xbox, for the launcher.

use crate::text::Text;
use es_utils::xbox::{language_code, set_language};
use std::ffi::OsStr;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// 0 when the language is automatic or unknown.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_xbox_language(language: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    language_code(unsafe { language.get() }).unwrap_or(0)
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_xbox_set_language(path: Text, language: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (path, language) = unsafe { (path.get(), language.get()) };
    set_language(Path::new(OsStr::from_bytes(path)), language).is_ok()
}
