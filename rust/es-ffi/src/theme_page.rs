//! The page that customizes a theme, or the list of the games of one system.

use crate::list::List;
use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::theme_page::{
    self as page, grid_setting, is_own_view, kept_choice, reset, Common, Shown, View as ThemeView,
    LIST_OPTIONS,
};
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

/// A view declared by the theme.
#[repr(C)]
pub struct View {
    name: Text,
    display_name: Text,
}

fn views(views: &[View]) -> Vec<ThemeView<'_>> {
    views
        .iter()
        .map(|view| {
            // SAFETY: guaranteed by the caller
            let (name, display_name) = unsafe { (view.name.get(), view.display_name.get()) };
            ThemeView { name, display_name }
        })
        .collect()
}

type AddStyle =
    unsafe extern "C" fn(context: *mut c_void, label: &Label, value: Text, is_chosen: bool);

/// Whether the page of the interface shows the theme configuration instead of the simple list styles.
///
/// # Safety
/// The function and its context are valid.
#[no_mangle]
pub extern "C" fn es_theme_shows_configuration(has_subsets: bool, has_grid_view: bool) -> bool {
    page::shows_configuration(has_subsets, has_grid_view)
}

/// Gives the styles of the list of the interface page.
///
/// # Safety
/// The texts and views are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_simple_styles(
    views_list: List<View>,
    has_system: bool,
    preference: Text,
    preference_exists: bool,
    context: *mut c_void,
    add: AddStyle,
) {
    // SAFETY: guaranteed by the caller
    let views = views(unsafe { views_list.get() });
    // SAFETY: guaranteed by the caller
    let preference = unsafe { preference.get() };
    for style in page::simple_styles(&views, has_system, preference, preference_exists) {
        let label = Label::from(style.label);
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label, style.value.into(), style.is_chosen) };
    }
}

/// Gives the styles of the theme configuration page. True if the list of styles is shown.
///
/// # Safety
/// The texts and views are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_config_styles(
    views_list: List<View>,
    has_system: bool,
    preference: Text,
    preference_exists: bool,
    context: *mut c_void,
    add: AddStyle,
) -> bool {
    // SAFETY: guaranteed by the caller
    let views = views(unsafe { views_list.get() });
    // SAFETY: guaranteed by the caller
    let preference = unsafe { preference.get() };
    let (styles, show_style) =
        page::config_styles(&views, has_system, preference, preference_exists);
    for style in styles {
        let label = Label::from(style.label);
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label, style.value.into(), style.is_chosen) };
    }
    show_style
}

/// Gives the sizes of the grid, with the one of the override chosen.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_grid_size_choices(
    override_x: f32,
    override_y: f32,
    context: *mut c_void,
    add: AddStyle,
) {
    for (size, is_chosen) in page::grid_size_choices(override_x, override_y) {
        let label = Label::from(Shown {
            text: size.as_bytes(),
            is_translated: true,
        });
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label, size.as_bytes().into(), is_chosen) };
    }
}

/// Gives the subsets in the order of the page: the ones that apply to some views come last.
///
/// # Safety
/// `has_applies` has `count` values, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_theme_subset_order(
    has_applies: *const u8,
    count: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize),
) {
    let applies = if count == 0 {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller
        let values = unsafe { std::slice::from_raw_parts(has_applies, count) };
        values
            .iter()
            .map(|value| *value != 0)
            .collect::<Vec<bool>>()
    };
    for place in page::subset_order(&applies) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
}
