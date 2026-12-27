//! The page that gives keys of the keyboard to the buttons of a pad. The mappings are those of one player.

use crate::keyboard::{give, read_all, set, AddMapping, MappingData};
use crate::list::List;
use crate::text::{Text, Texts};
use es_utils::key_editor::{self as editor, Change};
use std::ffi::c_void;

/// The texts are constants.
#[repr(C)]
pub struct Button {
    name: Text,
    label: Text,
    picture: Text,
}

#[repr(C)]
pub struct Row {
    name: Text,
    /// Several for a combination.
    buttons: List<Button>,
    /// The place of its mapping, or -1.
    mapping: isize,
}

/// Gives the rows of the page.
///
/// # Safety
/// The list and its texts are valid, and `add` accepts `context`. It only uses what it gets before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_key_rows(
    mappings: List<MappingData>,
    is_editable: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, row: &Row),
) {
    // SAFETY: guaranteed by the caller
    let players = unsafe { read_all(&mappings) };
    let mappings = players.first().map_or(&[][..], Vec::as_slice);
    for row in editor::rows(mappings, is_editable) {
        let buttons = row.buttons.iter().map(|button| Button {
            name: button.name.as_bytes().into(),
            label: button.label.as_bytes().into(),
            picture: button.picture.as_bytes().into(),
        });
        let buttons: Vec<Button> = buttons.collect();
        let data = Row {
            name: row.name.as_slice().into(),
            buttons: buttons.as_slice().into(),
            mapping: row.mapping.and_then(|at| at.try_into().ok()).unwrap_or(-1),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &data) };
    }
}

/// Gives the mappings after a change. False if nothing is different: nothing is given.
///
/// # Safety
/// The list and its texts are valid, and `add` accepts `out`.
unsafe fn changed(
    mappings: &List<MappingData>,
    out: *mut c_void,
    add: AddMapping,
    change: impl FnOnce(&mut Vec<es_utils::keyboard::Mapping>) -> bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let mut players = unsafe { read_all(mappings) };
    if players.is_empty() {
        players.push(Vec::new());
    }
    let is_changed = change(&mut players[0]);
    if is_changed {
        // SAFETY: guaranteed by the caller
        unsafe { give(&players, out, add) };
    }
    is_changed
}

/// Changes the keys of a row. Without keys, its mapping goes.
///
/// # Safety
/// The list and the texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_set_keys(
    mappings: List<MappingData>,
    name: Text,
    keys: Texts,
    out: *mut c_void,
    add: AddMapping,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, keys) = unsafe { (name.get(), Change::Keys(set(&keys))) };
    // SAFETY: guaranteed by the caller
    unsafe { changed(&mappings, out, add, |all| editor::change(all, name, keys)) }
}

/// # Safety
/// The list and the texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_describe(
    mappings: List<MappingData>,
    name: Text,
    description: Text,
    out: *mut c_void,
    add: AddMapping,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, text) = unsafe { (name.get(), description.get().to_vec()) };
    let text = Change::Description(text);
    // SAFETY: guaranteed by the caller
    unsafe { changed(&mappings, out, add, |all| editor::change(all, name, text)) }
}

/// Moves the mouse with a stick (`joystick1`), or not any more with an empty name.
///
/// # Safety
/// The list and the texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_key_set_mouse(
    mappings: List<MappingData>,
    stick: Text,
    out: *mut c_void,
    add: AddMapping,
) -> bool {
    // SAFETY: guaranteed by the caller
    let stick = unsafe { stick.get() };
    // SAFETY: guaranteed by the caller
    unsafe { changed(&mappings, out, add, |all| editor::set_mouse(all, stick)) }
}
