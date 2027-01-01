//! The page where the user filters the games. A filter is a `FilterIndexType`.

use crate::settings_page::Label;
use crate::text::{ByValue, Text, Texts};
use es_utils::filter_menu::{self as menu, Mode};
use es_utils::game_filters::{from_number, FILTERS};
use std::ffi::c_void;

/// The filters of the page, in their order, with their names, that are constants.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_filter_menu(
    ByValue(mode): ByValue<Mode>,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, filter: i32, label: Label),
) {
    for filter in menu::shown(mode) {
        let number = FILTERS.iter().find(|other| other.0 == filter);
        if let Some(number) = number.map(|other| other.1) {
            // SAFETY: guaranteed by the caller
            unsafe { add(context, number, menu::label(filter).into()) };
        }
    }
}

/// A value of a filter: a name to translate, after a sign or nothing.
#[repr(C)]
pub struct Value {
    sign: Text,
    name: Text,
}

/// The name is the key, or a constant.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_filter_value(filter: i32, key: Text) -> Value {
    // SAFETY: guaranteed by the caller
    let key = unsafe { key.get() };
    let (sign, name) = match from_number(filter) {
        Some(filter) => menu::value(filter, key),
        None => ("", key),
    };
    Value {
        sign: sign.as_bytes().into(),
        name: name.into(),
    }
}

/// The genres of the list, in its order: the place in `names` (`parent / genre`), the name to show, and whether it goes
/// under its parent.
///
/// # Safety
/// The texts are valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_filter_genres(
    names: Texts,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, place: usize, name: Text, is_child: bool),
) {
    // SAFETY: guaranteed by the caller
    let names = unsafe { names.get() };
    for row in menu::genres(&names) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, row.place, row.name.into(), row.is_child) };
    }
}

/// What the user can write on a game, with the sign that ES shows. The texts are constants.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_tags(
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, name: Text, sign: Text),
) {
    for (label, sign) in menu::TAGS {
        // SAFETY: guaranteed by the caller
        unsafe {
            add(
                context,
                label.text.as_bytes().into(),
                sign.as_bytes().into(),
            )
        };
    }
}

/// The signs of the tags of a game, from `a,b`. The texts are constants.
///
/// # Safety
/// The text is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_tag_signs(
    names: Text,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, sign: Text),
) {
    // SAFETY: guaranteed by the caller
    for sign in menu::tag_signs(unsafe { names.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, sign.as_bytes().into()) };
    }
}

/// The filters shown for the interface mode.
#[no_mangle]
pub extern "C" fn es_filter_mode_for(is_kid: bool, is_full: bool) -> Mode {
    menu::mode_for(is_kid, is_full)
}

/// Whether applying the page resets the system filter.
#[no_mangle]
pub extern "C" fn es_filter_resets_system_filter(
    has_selection: bool,
    selected_count: usize,
    total: usize,
) -> bool {
    menu::resets_system_filter(has_selection, selected_count, total)
}
