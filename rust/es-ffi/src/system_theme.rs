//! The variables of the theme of a system.

use crate::text::Text;
use es_utils::system_theme::{self, Input};
use std::ffi::c_void;

#[repr(C)]
pub struct ThemeVariables {
    show_help: bool,
    draw_clock: bool,
    architecture: Text,
    cheevos: bool,
    cheevos_username: Text,
    netplay: bool,
    netplay_username: Text,
    screen_width: i32,
    screen_height: i32,
    screen_ratio: Text,
    screen_vertical: bool,
    cheevos_supported: bool,
    is_collection: bool,
    netplay_supported: bool,
    autosave_supported: bool,
    sort_by_hardware: bool,
    hardware_type: Text,
    manufacturer: Text,
    is_game_system: bool,
    collection_show_system_info: bool,
    folder_view_mode: Text,
    release_year: i32,
    unknown_year: Text,
}

/// Gives each variable of the theme of a system to `add`.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_theme_variables(
    values: &ThemeVariables,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let input = unsafe {
        Input {
            show_help: values.show_help,
            draw_clock: values.draw_clock,
            architecture: values.architecture.get(),
            cheevos: values.cheevos,
            cheevos_username: values.cheevos_username.get(),
            netplay: values.netplay,
            netplay_username: values.netplay_username.get(),
            screen_width: values.screen_width,
            screen_height: values.screen_height,
            screen_ratio: values.screen_ratio.get(),
            screen_vertical: values.screen_vertical,
            cheevos_supported: values.cheevos_supported,
            is_collection: values.is_collection,
            netplay_supported: values.netplay_supported,
            autosave_supported: values.autosave_supported,
            sort_by_hardware: values.sort_by_hardware,
            hardware_type: values.hardware_type.get(),
            manufacturer: values.manufacturer.get(),
            is_game_system: values.is_game_system,
            collection_show_system_info: values.collection_show_system_info,
            folder_view_mode: values.folder_view_mode.get(),
            release_year: values.release_year,
            unknown_year: values.unknown_year.get(),
        }
    };
    let variables = system_theme::variables(&input);
    for (name, value) in &variables {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.as_slice().into(), value.as_slice().into()) }
    }
}
