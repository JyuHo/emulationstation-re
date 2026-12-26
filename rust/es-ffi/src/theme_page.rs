//! The page that customizes a theme, or the list of the games of one system.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::theme_page::{grid_setting, is_own_view, kept_choice, reset, Common, LIST_OPTIONS};
use std::ffi::c_void;

#[repr(C)]
pub struct ListOption {
    /// Empty when the option is under the same title as the one before.
    group: Label,
    label: Label,
    key: Text,
    common: Common,
    reloads_games: bool,
    resets_names: bool,
}

/// Gives the options of the list of a system.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_list_options(
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize, &ListOption),
) {
    for (at, option) in LIST_OPTIONS.iter().enumerate() {
        let option = ListOption {
            group: option.group.map_or_else(Label::empty, Label::from),
            label: option.label.into(),
            key: option.key.as_bytes().into(),
            common: option.common,
            reloads_games: option.reloads_games,
            resets_names: option.resets_names,
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, at, &option) };
    }
}

/// Gives the choices of the option `at`. `current`: the value of the system.
///
/// # Safety
/// The text is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_list_option_choices(
    at: usize,
    current: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &Label, Text, bool),
) {
    let Some(option) = LIST_OPTIONS.get(at) else {
        return;
    };
    // SAFETY: guaranteed by the caller
    let current = unsafe { current.get() };
    option.choices(current, |shown, value, is_chosen| {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &shown.into(), value.into(), is_chosen) };
    });
}

/// What the system has when it does not choose. The text is valid as long as `common`.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_list_option_default(at: usize, common: Text) -> Label {
    // SAFETY: guaranteed by the caller
    let common = unsafe { common.get() };
    let shown = LIST_OPTIONS.get(at).map(|option| option.default(common));
    shown.map_or_else(Label::empty, Label::from)
}

/// The value to keep for a choice of the theme: a part of `chosen`, or nothing. `is_system`: the page is the one of a
/// system, and `common` is what is chosen for all of them.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_kept_choice(
    chosen: Text,
    is_system: bool,
    common: Text,
    theme: Text,
) -> Text {
    // SAFETY: guaranteed by the caller
    let (chosen, common, theme) = unsafe { (chosen.get(), common.get(), theme.get()) };
    kept_choice(chosen, is_system.then_some(common), theme).into()
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_grid_setting(size: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (size, mut out) = unsafe { (size.get(), sink(out, append)) };
    out(&grid_setting(size));
}

/// Gives the settings to empty to go back to what the theme wants. `settings`: the names of all of them.
///
/// # Safety
/// The lists are valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_reset(
    settings: Texts,
    systems: Texts,
    empty: unsafe extern "C" fn(Text),
) {
    // SAFETY: guaranteed by the caller
    let (settings, systems) = unsafe { (settings.get(), systems.get()) };
    reset(&settings, &systems, |name| {
        // SAFETY: it accepts any text
        unsafe { empty(name.into()) };
    });
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_theme_is_own_view(view: Text) -> bool {
    // SAFETY: guaranteed by the caller
    is_own_view(unsafe { view.get() })
}
