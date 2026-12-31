//! The collections as systems.

use crate::disk::cache;
use crate::text::{sink, Append, Text};
use es_utils::collection_systems::{
    collections_folder, custom_config_path, filter_name, filtered_path, follow, hidden_system,
    in_auto_collections, is_extension_hidden, of_theme, of_user, selects_system, system_to_view,
    themes_of_systems, without, Change, Place, Shown, View,
};
use std::ffi::c_void;

/// Gives the names of the systems and of the collections that a theme draws, sorted.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_of_theme(
    theme: Text,
    use_cache: bool,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (theme, add) = unsafe { (theme.get(), sink(out, add)) };
    let names = of_theme(theme, use_cache.then(cache));
    names.iter().map(Vec::as_slice).for_each(add);
}

/// Gives the folder of the theme of each system of an `es_systems.cfg`.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_system_themes(file: Text, out: *mut c_void, add: Append) {
    // SAFETY: guaranteed by the caller
    let (file, add) = unsafe { (file.get(), sink(out, add)) };
    let themes = themes_of_systems(file);
    themes.iter().map(Vec::as_slice).for_each(add);
}

/// Gives each file of the folder of the collections of the user, with an empty name if it is not a collection.
///
/// # Safety
/// The path is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_of_user(
    folder: Text,
    use_cache: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, file: Text, name: Text),
) {
    // SAFETY: guaranteed by the caller
    let folder = unsafe { folder.get() };
    of_user(folder, use_cache.then(cache), |file, name| {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, file.into(), name.unwrap_or_default().into()) };
    });
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_extension_is_hidden(setting: Text, file: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { is_extension_hidden(setting.get(), file.get()) }
}

#[repr(C)]
pub struct ShownCollection {
    is_custom: bool,
    is_part: bool,
    has_theme: bool,
    has_logo: bool,
    shows_empty: bool,
    is_empty: bool,
    grouping: Text,
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_place(shown: &ShownCollection) -> Place {
    let shown = Shown {
        is_custom: shown.is_custom,
        is_part: shown.is_part,
        has_theme: shown.has_theme,
        has_logo: shown.has_logo,
        shows_empty: shown.shows_empty,
        is_empty: shown.is_empty,
        // SAFETY: guaranteed by the caller
        grouping: unsafe { shown.grouping.get() },
    };
    shown.place()
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_follow(
    collection: Text,
    is_there: bool,
    is_favorite: bool,
    play_count: Text,
    can_be_added: bool,
) -> Change {
    // SAFETY: guaranteed by the caller
    let (collection, play_count) = unsafe { (collection.get(), play_count.get()) };
    follow(collection, is_there, is_favorite, play_count, can_be_added)
}

/// False if the name is not in the setting.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_setting_without(
    setting: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (rest, mut out) = unsafe { (without(setting.get(), name.get()), sink(out, append)) };
    rest.inspect(|rest| out(rest)).is_some()
}

/// Which system shows a collection's list (`EsCollectionView`).
#[no_mangle]
pub extern "C" fn es_collection_view(
    is_in_bundle: bool,
    is_collection: bool,
    is_group_child: bool,
) -> View {
    system_to_view(is_in_bundle, is_collection, is_group_child)
}
/// The folder of the collections of the user.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_folder(data_path: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let path = collections_folder(unsafe { data_path.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// The file of a dynamic collection.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_filtered_path(
    data_path: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = filtered_path(unsafe { data_path.get() }, unsafe { name.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// The file of the games of a custom collection.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_custom_config_path(
    data_path: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let path = custom_config_path(unsafe { data_path.get() }, unsafe { name.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&path) }
}

/// The name of a dynamic collection, from the attribute of its root or the name of its file.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collection_filter_name(
    has_attribute: bool,
    attribute: Text,
    file: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let file = unsafe { file.get() };
    let name = if has_attribute {
        // SAFETY: guaranteed by the caller
        unsafe { attribute.get() }
    } else {
        filter_name(None, file)
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(name) }
}

/// Whether a new dynamic collection made from a system keeps only that system.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_selects_system(
    name: Text,
    is_collection: bool,
    is_game_system: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    selects_system(unsafe { name.get() }, is_collection, is_game_system)
}

/// Whether a file of a system goes in the automatic collections.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_in_auto_collections(
    name: Text,
    is_game_system: bool,
    platform_ignore: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    in_auto_collections(unsafe { name.get() }, is_game_system, platform_ignore)
}

/// Whether a system is hidden in the automatic collections.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_collection_hidden_system(
    hidden_setting: Text,
    show_hidden: bool,
    name: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    hidden_system(unsafe { hidden_setting.get() }, show_hidden, unsafe {
        name.get()
    })
}
