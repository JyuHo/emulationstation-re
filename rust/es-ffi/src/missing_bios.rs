//! The BIOS files that the emulators miss.

use crate::text::{sink, Append, Text, Texts};
use es_utils::missing_bios::{self as bios, Missing};
use std::ffi::c_void;

#[repr(C)]
pub struct File {
    status: Text,
    md5: Text,
    path: Text,
}

impl From<&Missing> for File {
    fn from(file: &Missing) -> Self {
        Self {
            status: file.status.as_slice().into(),
            md5: file.md5.as_slice().into(),
            path: file.path.as_slice().into(),
        }
    }
}

/// Reads the answer of `batocera-systems`: gives each system, then its files.
///
/// # Safety
/// The texts are valid, and the functions accept `context`. They only use what they get before they return.
#[no_mangle]
pub unsafe extern "C" fn es_missing_bios(
    lines: Texts,
    context: *mut c_void,
    add_system: unsafe extern "C" fn(*mut c_void, name: Text),
    add_file: unsafe extern "C" fn(*mut c_void, file: &File),
) {
    // SAFETY: guaranteed by the caller
    let lines = unsafe { lines.get() };
    for system in bios::read(&lines) {
        // SAFETY: guaranteed by the caller
        unsafe { add_system(context, system.name.as_slice().into()) };
        for file in &system.files {
            // SAFETY: guaranteed by the caller
            unsafe { add_file(context, &file.into()) };
        }
    }
}

/// What follows the status of a file.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_missing_bios_sum(md5: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (md5, mut out) = unsafe { (md5.get(), sink(out, append)) };
    out(&bios::after_status(md5));
}

/// The name of a group of the BIOS page. False when it is left out.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_missing_bios_page_group(
    bios_name: Text,
    known_names: Texts,
    known_full_names: Texts,
    only_installed: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (bios_name, names, full_names, mut out) = unsafe {
        (
            bios_name.get(),
            known_names.get(),
            known_full_names.get(),
            sink(out, append),
        )
    };
    let known = names.into_iter().zip(full_names);
    let Some(name) = bios::page_group(bios_name, known, only_installed) else {
        return false;
    };
    out(&name);
    true
}

/// The icon of a file of the BIOS page.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_missing_bios_file_icon(status: Text) -> Text {
    // SAFETY: guaranteed by the caller
    bios::file_icon(unsafe { status.get() }).as_bytes().into()
}

/// The label of the empty BIOS list.
#[no_mangle]
pub extern "C" fn es_missing_bios_empty_label() -> crate::settings_page::Label {
    es_utils::theme_page::Shown::from(bios::empty_label()).into()
}

/// The message when no BIOS file is missing.
#[no_mangle]
pub extern "C" fn es_missing_bios_none_found_label() -> crate::settings_page::Label {
    es_utils::theme_page::Shown::from(bios::none_found_label()).into()
}

/// Where the BIOS page is on the screen.
#[no_mangle]
pub extern "C" fn es_missing_bios_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> bios::Placement {
    bios::placement(screen_width, screen_height, full_screen)
}

/// The rows of the BIOS page.
#[no_mangle]
pub extern "C" fn es_missing_bios_rows(
    size_height: f32,
    screen_height: f32,
    title_height: f32,
    has_tabs: bool,
    buttons_height: f32,
) -> bios::Rows {
    bios::rows(
        size_height,
        screen_height,
        title_height,
        has_tabs,
        buttons_height,
    )
}

/// What a key does on the BIOS page.
#[no_mangle]
pub extern "C" fn es_missing_bios_key(is_down: bool, back: bool, start: bool) -> bios::Key {
    bios::key_action(is_down, back, start)
}
