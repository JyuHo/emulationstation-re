//! The entries of the main menu, of the one to quit, and of the menus of a game and of a list.

use crate::settings_page::Label;
use crate::text::{ByValue, Text};
use es_utils::option_menus::{Action, Kind, Menu};
use std::ffi::c_void;

#[repr(C)]
pub struct MenuEntry {
    kind: Kind,
    action: Action,
    label: Label,
    about: Label,
    question: Label,
    icon: Text,
}

/// Gives the entries of a menu. `facts`: what is true, the constants of the menu.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_option_menu(
    ByValue(menu): ByValue<Menu>,
    facts: u32,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &MenuEntry),
) {
    for entry in menu.entries(facts) {
        let entry = MenuEntry {
            kind: entry.kind,
            action: entry.action,
            label: entry.label.into(),
            about: entry.about.into(),
            question: entry.question.into(),
            icon: entry.icon.as_bytes().into(),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &entry) };
    }
}
