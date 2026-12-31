//! The settings that each system can have in its own way.

use crate::text::{sink, Append, Text};
use es_utils::system_settings;
use std::ffi::c_void;

/// A system setting with the global value as a fallback.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_bool_setting(global: bool, scoped: Text) -> bool {
    // SAFETY: guaranteed by the caller
    system_settings::bool_setting(global, unsafe { scoped.get() })
}

/// Whether the system shows the file names instead of the game names.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_show_filenames(global: bool, scoped: Text) -> bool {
    // SAFETY: guaranteed by the caller
    system_settings::show_filenames(global, unsafe { scoped.get() })
}

/// Gives how the folders of a system are shown.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_folder_view_mode(
    global: Text,
    scoped: Text,
    is_bundle: bool,
    is_windows_installers: bool,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (global, scoped) = unsafe { (global.get(), scoped.get()) };
    let mode = system_settings::folder_view_mode(global, scoped, is_bundle, is_windows_installers);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(mode) }
}

/// Whether a system shows the favorites icon.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_show_favorites_icon(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    system_settings::show_favorites_icon(unsafe { name.get() })
}

/// Whether a system may show the RetroAchievements icon.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_cheevos_icon_applies(name: Text, global_cheevos: bool) -> bool {
    // SAFETY: guaranteed by the caller
    system_settings::cheevos_icon_applies(unsafe { name.get() }, global_cheevos)
}

/// Whether the icon is shown for this system.
#[no_mangle]
pub extern "C" fn es_system_show_cheevos_icon(is_collection: bool, is_supported: bool) -> bool {
    system_settings::show_cheevos_icon(is_collection, is_supported)
}

/// A setting chosen from a list, unless it is empty or `auto`.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_choice_setting(global: Text, scoped: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    let (global, scoped) = unsafe { (global.get(), scoped.get()) };
    system_settings::choice_setting(global, scoped)
}
