//! The page of the collections, and the entries of the guns in the one of the controllers.

use crate::list::List;
use crate::settings_page::Label;
use crate::text::{sink, Append, Text, Texts};
use es_utils::collections::Kind;
use es_utils::collections_page::{self as page, Collection};
use es_utils::settings_page::controllers::{self, Gun};
use es_utils::settings_page::Part;
use std::ffi::c_void;

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_systems_are_by_maker(order: Text, has_makers: bool) -> bool {
    // SAFETY: guaranteed by the caller
    page::is_by_maker(unsafe { order.get() }, has_makers)
}

#[repr(C)]
pub struct ListedCollection {
    /// `CollectionSystemType`
    kind: i32,
    is_always_shown: bool,
    has_games: bool,
}

type AddCollection = unsafe extern "C" fn(out: *mut c_void, place: usize, group: Label);

/// Gives the automatic collections of the list, with the title of the group that each one starts, or an empty text.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_shown(
    collections: List<ListedCollection>,
    out: *mut c_void,
    add: AddCollection,
) {
    // SAFETY: guaranteed by the caller
    let collections = unsafe { collections.get() }.iter();
    let collections: Vec<_> = collections
        .map(|collection| Collection {
            kind: Kind::from_number(collection.kind),
            is_always_shown: collection.is_always_shown,
            has_games: collection.has_games,
        })
        .collect();
    for (place, group) in page::shown(&collections) {
        let group = group.map_or_else(Label::empty, Label::from);
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place, group) }
    }
}

/// Gives the systems that can leave a group.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_grouped_systems(
    group: Text,
    is_system: bool,
    systems: Texts,
    hides_unique: bool,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (group, systems, mut out) = unsafe { (group.get(), systems.get(), sink(out, add)) };
    for system in page::grouped(group, is_system, systems, hides_unique) {
        out(system);
    }
}

/// Whether an automatic collection has games to show.
#[no_mangle]
pub extern "C" fn es_collections_has_games(
    is_populated: bool,
    has_children: bool,
    has_arcade_system: bool,
) -> bool {
    page::has_games(is_populated, has_children, has_arcade_system)
}

/// Gives the custom collections in display order: editable ones first, then dynamic ones.
///
/// # Safety
/// `isDynamic` has `count` bytes, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_custom_order(
    is_dynamic: *const u8,
    count: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, usize),
) {
    let is_dynamic: Vec<bool> = if count == 0 {
        Vec::new()
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(is_dynamic, count) }
            .iter()
            .map(|value| *value != 0)
            .collect()
    };
    for place in page::custom_order(&is_dynamic) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
}

/// Gives the group names sorted by their bytes.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_sorted_groups(
    names: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    for name in page::sorted_groups(&names) {
        out(&name);
    }
}

/// Gives the setting key that tells that a system or a group leaves its group.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_ungroup_key(name: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let key = page::ungroup_key(unsafe { name.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&key) };
}

/// Gives a setting that is a list of names, once some of the `listed` ones are chosen. False if it stays the same.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_names_after(
    setting: Text,
    separator: u8,
    listed: Texts,
    chosen: Texts,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (setting, listed, chosen) = unsafe { (setting.get(), listed.get(), chosen.get()) };
    let after = page::after(setting, separator, &listed, &chosen);
    if let Some(after) = &after {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(after) }
    }
    after.is_some()
}

#[repr(C)]
pub struct PluggedGun {
    name: Text,
    has_border: bool,
}

type AddPage = unsafe extern "C" fn(out: *mut c_void, part: Part, label: Label);

/// Gives the pages of the guns that can be used.
///
/// # Safety
/// The lists and their texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_gun_pages(
    guns: List<PluggedGun>,
    pads: Texts,
    mice: Texts,
    out: *mut c_void,
    add: AddPage,
) {
    // SAFETY: guaranteed by the caller
    let (guns, pads, mice) = unsafe { (guns.get(), pads.get(), mice.get()) };
    let guns = guns.iter().map(|gun| Gun {
        // SAFETY: guaranteed by the caller
        name: unsafe { gun.name.get() },
        has_border: gun.has_border,
    });
    for (part, label) in controllers::gun_pages(&guns.collect::<Vec<_>>(), &pads, &mice) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, part, label.into()) }
    }
}

/// A comma list with a name added at its end.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_collections_appended(
    shown: Text,
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (shown, name, mut out) = unsafe { (shown.get(), name.get(), sink(out, append)) };
    out(&es_utils::collections::appended(shown, name));
}
