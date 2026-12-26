//! What the user chose for each theme.

use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::theme_files::{self, System};
use std::ffi::c_void;

/// Reads a setting of ES.
pub type Get = unsafe extern "C" fn(name: Text, out: *mut c_void, append: Append);
pub type Set = unsafe extern "C" fn(out: *mut c_void, name: Text, value: Text);

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_setting(choice: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (choice, mut out) = unsafe { (choice.get(), sink(out, append)) };
    out(&theme_files::setting(choice));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_system_setting(
    theme_folder: Text,
    choice: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (folder, choice, mut out) =
        unsafe { (theme_folder.get(), choice.get(), sink(out, append)) };
    out(&theme_files::system_setting(folder, choice));
}

/// `systems` and `theme_folders` have the same length.
///
/// # Safety
/// The lists are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_file_write(
    choices: &Texts,
    systems: &Texts,
    theme_folders: &Texts,
    get: Get,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (choices, names, folders) = unsafe { (choices.get(), systems.get(), theme_folders.get()) };
    let systems: Vec<System> = names
        .into_iter()
        .zip(folders)
        .map(|(name, theme_folder)| System { name, theme_folder })
        .collect();
    let file = theme_files::write(&choices, &systems, |name| {
        let mut value = Vec::<u8>::new();
        // SAFETY: `append_to_vec` accepts a vector of bytes
        unsafe { get(name.into(), (&raw mut value).cast(), append_to_vec) };
        value
    });
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&file);
}

/// # Safety
/// The text is valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_file_read(file: Text, out: *mut c_void, set: Set) {
    // SAFETY: guaranteed by the caller
    let file = unsafe { file.get() };
    theme_files::read(file, |name, value| {
        // SAFETY: guaranteed by the caller
        unsafe { set(out, name.into(), value.into()) }
    });
}
