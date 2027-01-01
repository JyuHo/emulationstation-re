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

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_locale_is_untranslated(locale: Text) -> bool {
    // SAFETY: guaranteed by the caller
    language::is_untranslated(unsafe { locale.get() })
}

/// The language of the environment on Unix, from the four variables of gettext.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_locale_unix_language(
    language_env: Text,
    lc_all: Text,
    lc_messages: Text,
    lang: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (language_env, lc_all, lc_messages, lang) = unsafe {
        (
            language_env.get(),
            lc_all.get(),
            lc_messages.get(),
            lang.get(),
        )
    };
    let value = language::unix_language(language_env, lc_all, lc_messages, lang);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&value) }
}

/// The language of Windows, from `LANGUAGE` and the locale name of the user.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_locale_windows_language(
    language_env: Text,
    user_locale: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (language_env, user_locale) = unsafe { (language_env.get(), user_locale.get()) };
    let value = language::windows_language(language_env, user_locale);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&value) }
}

/// The language of the texts: the setting when it is not empty, else the one of the system.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_locale_choose_language(
    setting: Text,
    system: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (setting, system) = unsafe { (setting.get(), system.get()) };
    let value = language::chosen_language(setting, system);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&value) }
}

/// Whether the language is written from right to left.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_locale_is_rtl(language: Text) -> bool {
    // SAFETY: guaranteed by the caller
    language::is_rtl(unsafe { language.get() })
}
