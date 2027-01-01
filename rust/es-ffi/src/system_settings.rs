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

/// Normalizes a view mode: `automatic` is the empty mode.
///
/// # Safety
/// The text is valid, and the result points into it.
#[no_mangle]
pub unsafe extern "C" fn es_system_view_mode(mode: Text) -> Text {
    // SAFETY: guaranteed by the caller
    es_utils::system_view_settings::view_mode(unsafe { mode.get() }).into()
}

/// The grid size setting, without trailing zeros and without `0 0`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_grid_size_setting(text: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let result = es_utils::system_view_settings::grid_size_setting(unsafe { text.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&result) }
}

/// The key of a setting of a system: `<system>.<setting>`.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_setting_key(
    system: Text,
    setting: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (system, setting) = unsafe { (system.get(), setting.get()) };
    let key = system_settings::setting_key(system, setting);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&key) }
}

/// The key of the setting that shows file names: the one of the parent group when there is one.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_show_filenames_key(
    has_group: bool,
    group: Text,
    system: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (group, system) = unsafe { (group.get(), system.get()) };
    let key = system_settings::show_filenames_key(has_group, group, system);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&key) }
}

/// Whether a system shows favorites first: only when it shows the favorites icon.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_show_favorites_first(
    name: Text,
    global: bool,
    scoped: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, scoped) = unsafe { (name.get(), scoped.get()) };
    system_settings::favorites_first(name, global, scoped)
}

/// Whether a system is a game system: false for the retropie and retrobat placeholders.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_is_game_system(name: Text) -> bool {
    // SAFETY: guaranteed by the caller
    system_settings::is_game_system(unsafe { name.get() })
}

/// The depth of folders indexed under the roms of a system; 0 is unlimited.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_system_index_directory_depth(global: i32, scoped: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    system_settings::index_directory_depth(global, unsafe { scoped.get() })
}

/// What `SystemData::setSystemViewMode` keeps and writes.
#[repr(C)]
pub struct ViewModeChangeData {
    changed: bool,
    mode: Text,
    default_view: Text,
    grid_size: Text,
}

/// The normalized mode, whether the view changes and the settings to write.
///
/// # Safety
/// The texts are valid, and `set` accepts `out` and copies the texts.
#[no_mangle]
pub unsafe extern "C" fn es_system_view_mode_change(
    current_mode: Text,
    requested_mode: Text,
    current_x: f32,
    current_y: f32,
    requested_x: f32,
    requested_y: f32,
    grid_text: Text,
    out: *mut c_void,
    set: unsafe extern "C" fn(out: *mut c_void, change: &ViewModeChangeData),
) {
    // SAFETY: guaranteed by the caller
    let (current_mode, requested_mode, grid_text) =
        unsafe { (current_mode.get(), requested_mode.get(), grid_text.get()) };
    let change = es_utils::system_view_settings::view_mode_change(
        current_mode,
        requested_mode,
        [current_x, current_y],
        [requested_x, requested_y],
        grid_text,
    );
    let data = ViewModeChangeData {
        changed: change.changed,
        mode: change.mode.as_slice().into(),
        default_view: change.default_view.as_slice().into(),
        grid_size: change.grid_size.as_slice().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) }
}
