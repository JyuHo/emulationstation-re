//! The languages and the region of games.

use crate::text::{sink, Append, Text};
use es_utils::language::{self, Languages};
use std::ffi::c_void;

/// Gives the region, that can be empty, then each language. `system` is empty if the game has none.
///
/// # Safety
/// The texts are valid, and `append` accepts `region`, as `add` accepts `languages`.
#[no_mangle]
pub unsafe extern "C" fn es_language_parse(
    name: Text,
    system: Text,
    is_arcade: bool,
    locale: Text,
    region: *mut c_void,
    append: Append,
    languages: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name, system, locale) = unsafe { (name.get(), system.get(), locale.get()) };
    let mut found = Languages::parse(name, locale);
    if !system.is_empty() {
        found.complete(name, system, is_arcade);
    }
    // SAFETY: guaranteed by the caller
    let (mut region, mut add) = unsafe { (sink(region, append), sink(languages, add)) };
    region(found.region.as_bytes());
    found
        .languages
        .iter()
        .for_each(|language| add(language.as_bytes()));
}

/// Gives the name of a flag.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_language_flag(
    languages: Text,
    region: Text,
    locale: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (languages, region, locale) = unsafe { (languages.get(), region.get(), locale.get()) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&language::flag(languages, region, locale)) }
}
