//! The choices of the menus.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::menu_choices::{self, Indexed};
use std::ffi::c_void;

/// A part of the line.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_sound_id(line: Text) -> Text {
    // SAFETY: guaranteed by the caller
    let line = unsafe { line.get() };
    menu_choices::sound_id(line).into()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_sound_name(line: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (line, mut out) = unsafe { (line.get(), sink(out, append)) };
    out(&menu_choices::sound_name(line));
}

/// # Safety
/// The lists are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_choices_left_out(
    all: Texts,
    kept: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (all, kept, mut out) = unsafe { (all.get(), kept.get(), sink(out, append)) };
    out(&menu_choices::left_out(&all, &kept));
}

#[no_mangle]
pub extern "C" fn es_language_count() -> usize {
    menu_choices::LANGUAGES.len()
}

/// # Safety
/// The output pointers are valid.
#[no_mangle]
pub unsafe extern "C" fn es_language_at(
    index: usize,
    code: *mut Text,
    label: *mut Text,
    is_rtl: *mut bool,
) -> bool {
    let Some(language) = menu_choices::LANGUAGES.get(index) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe {
        *code = language.code.as_bytes().into();
        *label = language.label.as_bytes().into();
        *is_rtl = language.is_rtl;
    }
    true
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_language_selected(code: Text, current: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (code, current) = unsafe { (code.get(), current.get()) };
    menu_choices::language_selected(code, current)
}

#[repr(u8)]
pub enum IndexRow {
    Hidden,
    Shown,
    Checked,
}

/// A system in the page that indexes the games.
#[no_mangle]
pub extern "C" fn es_index_row(
    system: Indexed,
    for_netplay: bool,
    for_achievements: bool,
    is_any_open: bool,
) -> IndexRow {
    match menu_choices::index(system, for_netplay, for_achievements, is_any_open) {
        None => IndexRow::Hidden,
        Some(false) => IndexRow::Shown,
        Some(true) => IndexRow::Checked,
    }
}

/// Gives the choices of the power saving mode.
///
/// # Safety
/// The text is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_power_saver_choices(
    current: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Label, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let current = unsafe { current.get() };
    for (choice, is_chosen) in menu_choices::power_saver_choices(current) {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                context,
                choice.label.into(),
                choice.value.as_bytes().into(),
                is_chosen,
            )
        };
    }
}

/// Whether choosing this power saving mode turns the sounds off.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_power_saver_turns_sounds_off(current: Text, selected: Text) -> bool {
    // SAFETY: guaranteed by the caller
    let (current, selected) = unsafe { (current.get(), selected.get()) };
    menu_choices::power_saver_turns_sounds_off(current, selected)
}

/// The time zone that the page chooses.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_timezone_selected(current: Text, available: Texts) -> Text {
    // SAFETY: guaranteed by the caller
    let (current, available) = unsafe { (current.get(), available.get()) };
    menu_choices::timezone_selected(current, &available).into()
}

/// Whether the user interface mode asks for the unlocking code.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_ui_mode_needs_confirmation(selected: Text) -> bool {
    // SAFETY: guaranteed by the caller
    menu_choices::ui_mode_needs_confirmation(unsafe { selected.get() })
}

/// Whether leaving the kid mode goes straight to the full interface.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_exit_kid_mode_direct(mode: Text) -> bool {
    // SAFETY: guaranteed by the caller
    menu_choices::exit_kid_mode_direct(unsafe { mode.get() })
}

/// Gives the choices of the log level.
///
/// # Safety
/// The text is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_log_level_choices(
    current: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Label, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let current = unsafe { current.get() };
    for (choice, is_chosen) in menu_choices::log_level_choices(current) {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                context,
                choice.label.into(),
                choice.value.as_bytes().into(),
                is_chosen,
            )
        };
    }
}

/// The value of the setting of a chosen log level.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_log_level_setting(selected: Text) -> Text {
    // SAFETY: guaranteed by the caller
    menu_choices::log_level_setting(unsafe { selected.get() }).into()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_brightness_suffix(number: usize, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&menu_choices::brightness_suffix(number)) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_brightness_setting(number: usize, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&menu_choices::brightness_setting(number)) }
}

/// The name of the game started at startup.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_boot_game_label(path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (path, mut out) = unsafe { (path.get(), sink(out, append)) };
    out(&menu_choices::boot_game_label(path));
}

/// Whether the RetroAchievements entry is shown in the game settings.
///
/// # Safety
/// No pointer is used.
#[no_mangle]
pub extern "C" fn es_game_achievements_entry_shown(
    global_on: bool,
    menu_item: bool,
    has_username: bool,
) -> bool {
    menu_choices::game_achievements_entry_shown(global_on, menu_item, has_username)
}

/// Whether the automatic controllers switch is shown.
#[no_mangle]
pub extern "C" fn es_autoconfig_controllers_shown(
    has_global_option: bool,
    any_compatible: bool,
) -> bool {
    menu_choices::autoconfig_controllers_shown(has_global_option, any_compatible)
}

/// Whether a system has a page of advanced configuration.
#[no_mangle]
pub extern "C" fn es_system_configuration_shown(
    is_collection: bool,
    is_game_system: bool,
    ignore_platform: bool,
    has_features: bool,
    has_emulator_selection: bool,
) -> bool {
    menu_choices::system_configuration_shown(
        is_collection,
        is_game_system,
        ignore_platform,
        has_features,
        has_emulator_selection,
    )
}

/// Whether a system is in the emulator settings page.
#[no_mangle]
pub extern "C" fn es_emulator_settings_shown(
    is_collection: bool,
    emulator_count: usize,
    first_core_count: usize,
) -> bool {
    menu_choices::emulator_settings_shown(is_collection, emulator_count, first_core_count)
}

/// Whether the decorations can be chosen for an emulator.
///
/// # Safety
/// No pointer is used.
#[no_mangle]
pub extern "C" fn es_decorations_available(
    is_retroarch: bool,
    retroarch_supported: bool,
    is_standalone_bezel: bool,
    bezel_enabled: bool,
) -> bool {
    menu_choices::decorations_available(
        is_retroarch,
        retroarch_supported,
        is_standalone_bezel,
        bezel_enabled,
    )
}

/// Whether an entry of a list with AUTO is selected. `place`: -1 for AUTO.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_auto_choice_selected(values: Texts, current: Text, place: i32) -> bool {
    // SAFETY: guaranteed by the caller
    let (values, current) = unsafe { (values.get(), current.get()) };
    menu_choices::auto_choice_selected(&values, current, place)
}

/// An emulator of a configuration page, and its cores.
#[repr(C)]
pub struct EmulatorChoice {
    name: Text,
    cores: Texts,
}

/// Gives the choices of emulator and core of a configuration page.
///
/// # Safety
/// The texts are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_configuration_emulator_choices(
    emulators: crate::list::List<EmulatorChoice>,
    current_emulator: Text,
    current_core: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &Label, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { emulators.get() };
    let mut list = Vec::with_capacity(emulators.len());
    for emulator in emulators {
        // SAFETY: guaranteed by the caller
        let (name, cores) = unsafe { (emulator.name.get(), emulator.cores.get()) };
        list.push(menu_choices::EmulatorChoice { name, cores });
    }
    // SAFETY: guaranteed by the caller
    let (current_emulator, current_core) = unsafe { (current_emulator.get(), current_core.get()) };
    for row in menu_choices::configuration_emulator_choices(&list, current_emulator, current_core) {
        let label = Label::from(es_utils::theme_page::Shown {
            text: &row.label,
            is_translated: row.label_is_translated,
        });
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label, row.value.as_slice().into(), row.is_chosen) };
    }
}

/// The emulator and the core of a chosen value. They are parts of the chosen text.
///
/// # Safety
/// The text and the outputs are valid.
#[no_mangle]
pub unsafe extern "C" fn es_split_emulator_choice(
    selected: Text,
    emulator: *mut Text,
    core: *mut Text,
) {
    // SAFETY: guaranteed by the caller
    let selected = unsafe { selected.get() };
    let (found_emulator, found_core) = menu_choices::split_emulator_choice(selected);
    // SAFETY: guaranteed by the caller
    unsafe {
        *emulator = found_emulator.into();
        *core = found_core.into();
    }
}

/// Gives the choices of emulators of a system settings page, with AUTO first.
///
/// # Safety
/// The texts are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_system_emulator_choices(
    emulators: crate::list::List<EmulatorChoice>,
    current: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &Label, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { emulators.get() };
    let mut names = Vec::with_capacity(emulators.len());
    for emulator in emulators {
        // SAFETY: guaranteed by the caller
        names.push(unsafe { emulator.name.get() });
    }
    // SAFETY: guaranteed by the caller
    let current = unsafe { current.get() };
    for row in menu_choices::auto_choice_rows(&names, current) {
        let label = Label::from(es_utils::theme_page::Shown {
            text: row.label,
            is_translated: row.is_translated,
        });
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label, row.value.into(), row.is_chosen) };
    }
}

/// Gives the choices of cores of an emulator, with AUTO first.
///
/// # Safety
/// The texts are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_system_core_choices(
    emulators: crate::list::List<EmulatorChoice>,
    emulator_name: Text,
    current: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &Label, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let emulators = unsafe { emulators.get() };
    // SAFETY: guaranteed by the caller
    let emulator_name = unsafe { emulator_name.get() };
    let mut names = Vec::new();
    for emulator in emulators {
        // SAFETY: guaranteed by the caller
        let name = unsafe { emulator.name.get() };
        if name != emulator_name {
            continue;
        }
        // SAFETY: guaranteed by the caller
        let cores = unsafe { emulator.cores.get() };
        names.extend(cores);
    }
    // SAFETY: guaranteed by the caller
    let current = unsafe { current.get() };
    for row in menu_choices::auto_choice_rows(&names, current) {
        let label = Label::from(es_utils::theme_page::Shown {
            text: row.label,
            is_translated: row.is_translated,
        });
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label, row.value.into(), row.is_chosen) };
    }
}
