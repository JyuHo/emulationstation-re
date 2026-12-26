//! The entries of the menus of a game and of a list.

use crate::settings_page::Label;
use es_utils::option_menus::{Action, Kind, Menu};
use std::ffi::c_void;

#[repr(C)]
pub struct MenuEntry {
    kind: Kind,
    action: Action,
    label: Label,
}

/// Gives the entries of a menu. `facts`: what is true of the game or of the list.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_option_menu(
    menu: Menu,
    facts: u32,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &MenuEntry),
) {
    for entry in menu.entries(facts) {
        let entry = MenuEntry {
            kind: entry.kind,
            action: entry.action,
            label: entry.label.into(),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &entry) };
    }
}
