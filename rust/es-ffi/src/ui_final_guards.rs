//! The last rules of the pages of the interface, kept in the modules of the other parts of the
//! interface: the metadata lists, the decorations, the folders, the keyboard layouts, the
//! emulators, the updates, the row values, the NetPlay launch and the grid sizes.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::{
    decorations, disk, menu_choices, metadata_editor, netplay_page, path, self_update,
    settings_page, theme_page,
};
use std::ffi::c_void;

/// Gives the choices of a list of names: the known ones with whether they are chosen, then the
/// unknown names in their order.
///
/// # Safety
/// The texts are valid, and the callbacks accept `context` and only use the texts during the call.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_list_choices(
    value: Text,
    known: Texts,
    context: *mut c_void,
    add_known: unsafe extern "C" fn(*mut c_void, usize, bool),
    add_unknown: unsafe extern "C" fn(*mut c_void, Text),
) {
    // SAFETY: guaranteed by the caller
    let (value, known) = unsafe { (value.get(), known.get()) };
    let (chosen, unknown) = metadata_editor::list_choices(value, &known);
    for (index, is_chosen) in chosen.into_iter().enumerate() {
        // SAFETY: guaranteed by the caller
        unsafe { add_known(context, index, is_chosen) };
    }
    for name in unknown {
        // SAFETY: guaranteed by the caller
        unsafe { add_unknown(context, name.into()) };
    }
}

/// Gives the value of a list of names, the chosen ones then the unknown ones.
///
/// # Safety
/// The texts are valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_metadata_list_value(
    chosen: Texts,
    unknown: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (chosen, unknown) = unsafe { (chosen.get(), unknown.get()) };
    let value = metadata_editor::list_value(&chosen, &unknown);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&value) };
}

/// The label of a choice of decorations.
///
/// # Safety
/// The texts are valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_label(
    data: Text,
    auto_label: Text,
    none_label: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (data, auto_label, none_label) =
        unsafe { (data.get(), auto_label.get(), none_label.get()) };
    let label = decorations::choice_label(data, auto_label, none_label);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&label) };
}

/// Whether a choice is the one named by the setting.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_selected(
    bezel: Text,
    item: Text,
    auto_label: Text,
    none_label: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (bezel, item, auto_label, none_label) =
        unsafe { (bezel.get(), item.get(), auto_label.get(), none_label.get()) };
    decorations::choice_selected(bezel, item, auto_label, none_label)
}

/// The value of the setting for a chosen name. It points into `selected` or is a constant.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_saved(
    selected: Text,
    auto_label: Text,
    none_label: Text,
) -> Text {
    // SAFETY: guaranteed by the caller
    let (selected, auto_label, none_label) =
        unsafe { (selected.get(), auto_label.get(), none_label.get()) };
    decorations::saved_value(selected, auto_label, none_label).into()
}

/// Gives the places of the decoration sets sorted by name, keeping the first of two equal names.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_order(
    names: Texts,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize),
) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    for place in decorations::order(&names) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
}

type AddDecorationSet = unsafe extern "C" fn(*mut c_void, Text, Text, Text);

/// Gives the decoration sets found in the folders: their name, their folder and their picture.
/// Hidden entries are left out, as the folder listing of ES does.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_decoration_sets(
    roots: Texts,
    system: Text,
    use_cache: bool,
    out: *mut c_void,
    add: AddDecorationSet,
) {
    // SAFETY: guaranteed by the caller
    let (roots, system) = unsafe { (roots.get(), system.get()) };
    let cache = use_cache.then(crate::disk::cache);
    let state = |path: &[u8]| match cache {
        Some(cache) => cache.state(path),
        None => disk::state(path),
    };
    let mut is_dir = |path: &[u8]| state(path).is_folder;
    let mut list = |path: &[u8]| {
        disk::list(path, cache)
            .into_iter()
            .filter(|item| !disk::is_hidden(&item.path))
            .map(|item| item.path)
            .collect()
    };
    let mut exists = |path: &[u8]| state(path).exists;
    let sets = decorations::discover_sets(&roots, system, &mut is_dir, &mut list, &mut exists);
    for set in &sets {
        // SAFETY: guaranteed by the caller; `add` copies the texts during the call
        unsafe {
            add(
                out,
                set.name.as_slice().into(),
                set.path.as_slice().into(),
                set.image.as_slice().into(),
            )
        };
    }
}

/// A folder as the settings keep it, with `~/` for the home folder.
///
/// # Safety
/// The texts are valid, and `append` copies what it receives.
#[no_mangle]
pub unsafe extern "C" fn es_folder_setting(
    folder: Text,
    home_with_slash: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (folder, home_with_slash) = unsafe { (folder.get(), home_with_slash.get()) };
    let setting = path::home_setting(folder, home_with_slash);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&setting) };
}

#[repr(C)]
pub struct KeyboardEntry {
    code: Text,
    label: Text,
    selected: bool,
}

impl From<menu_choices::KeyboardEntry<'_>> for KeyboardEntry {
    fn from(entry: menu_choices::KeyboardEntry<'_>) -> Self {
        Self {
            code: entry.code.into(),
            label: entry.label.into(),
            selected: entry.selected,
        }
    }
}

/// Gives the keyboard layouts, with the current one added last when it is not listed.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_layouts(
    entries: Texts,
    current: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, *const KeyboardEntry),
) {
    // SAFETY: guaranteed by the caller
    let (entries, current) = unsafe { (entries.get(), current.get()) };
    for entry in menu_choices::keyboard_layouts(&entries, current) {
        let view = KeyboardEntry::from(entry);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) };
    }
}

/// Gives the keyboard variants of a layout, and whether NONE is the choice.
///
/// # Safety
/// The texts are valid, `none_selected` is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_variants(
    entries: Texts,
    selected: Text,
    none_selected: *mut bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, *const KeyboardEntry),
) {
    // SAFETY: guaranteed by the caller
    let (entries, selected) = unsafe { (entries.get(), selected.get()) };
    let variants = menu_choices::keyboard_variants(&entries, selected);
    // SAFETY: guaranteed by the caller
    unsafe { *none_selected = variants.none_selected };
    for entry in variants.entries {
        let view = KeyboardEntry::from(entry);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &view) };
    }
}

/// Whether a keyboard layout or variant changed.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_changed(
    layout: Text,
    variant: Text,
    current_layout: Text,
    current_variant: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (layout, variant, current_layout, current_variant) = unsafe {
        (
            layout.get(),
            variant.get(),
            current_layout.get(),
            current_variant.get(),
        )
    };
    menu_choices::keyboard_changed(layout, variant, current_layout, current_variant)
}

/// Whether the emulator is RetroArch.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_is_retroarch(emulator: Text) -> bool {
    // SAFETY: guaranteed by the caller
    menu_choices::is_retroarch_emulator(unsafe { emulator.get() })
}

/// Whether the emulator draws its own bezels.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_emulator_is_standalone_bezel(emulator: Text) -> bool {
    // SAFETY: guaranteed by the caller
    menu_choices::is_standalone_bezel_emulator(unsafe { emulator.get() })
}

/// Whether the decorations of an emulator are offered in the options of the features. The backend is only asked
/// when the emulator has standalone bezels.
///
/// # Safety
/// The text is valid, and `bezel_enabled` has no arguments and only reads what it needs.
#[no_mangle]
pub unsafe extern "C" fn es_feature_decorations_shown(
    emulator: Text,
    is_global: bool,
    bezel_enabled: unsafe extern "C" fn() -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let emulator = unsafe { emulator.get() };
    menu_choices::feature_decorations_shown_with(emulator, is_global, || {
        // SAFETY: guaranteed by the caller
        unsafe { bezel_enabled() }
    })
}

/// Gives the choices of the update channel.
///
/// # Safety
/// The text is valid, and `add` accepts `context` and only uses the texts during the call.
#[no_mangle]
pub unsafe extern "C" fn es_update_channel_choices(
    current: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, Label, Text, bool),
) {
    // SAFETY: guaranteed by the caller
    let current = unsafe { current.get() };
    for (choice, is_chosen) in menu_choices::update_channel_choices(current) {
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

/// What stops ES from installing an update. The helper is asked only when the platform and the package allow it.
///
/// # Safety
/// The text is valid, and `can_install` only uses the text during the call.
#[no_mangle]
pub unsafe extern "C" fn es_update_block(
    platform: Text,
    has_package: bool,
    can_install: unsafe extern "C" fn(Text) -> bool,
) -> self_update::BlockReason {
    // SAFETY: guaranteed by the caller
    let platform = unsafe { platform.get() };
    self_update::block_reason_with(platform, has_package, || {
        // SAFETY: guaranteed by the caller
        unsafe { can_install(platform.into()) }
    })
}

/// The value of a switch with a store that keeps the opposite.
#[no_mangle]
pub extern "C" fn es_settings_row_bool(stored: bool, reversed: bool) -> bool {
    settings_page::row_bool(stored, reversed)
}

/// The number shown by the whole number of a slider.
#[no_mangle]
pub extern "C" fn es_settings_row_number(stored: i32, scale: i32) -> f32 {
    settings_page::row_number(stored, scale)
}

/// The whole number kept for the number of a slider.
#[no_mangle]
pub extern "C" fn es_settings_row_set_number(number: f32, scale: i32) -> i32 {
    settings_page::row_set_number(number, scale)
}

#[repr(C)]
pub struct NetplayLaunchChoice {
    icon: Text,
    label: Label,
    is_watch: bool,
}

/// Gives the choices for starting a game of the NetPlay lobby.
///
/// # Safety
/// `add` accepts `context` and only uses the choice during the call.
#[no_mangle]
pub unsafe extern "C" fn es_netplay_launch_choices(
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, *const NetplayLaunchChoice),
) {
    for choice in netplay_page::launch_choices() {
        let view = NetplayLaunchChoice {
            icon: choice.icon.as_bytes().into(),
            label: choice.label.into(),
            is_watch: choice.is_watch,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &view) };
    }
}

/// Gives the sizes offered for the grid of the games.
///
/// # Safety
/// `append` copies what it receives into `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_grid_sizes(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    for size in theme_page::GRID_SIZES {
        out(size.as_bytes());
    }
}
