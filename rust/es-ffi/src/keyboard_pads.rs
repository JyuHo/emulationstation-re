//! A keyboard that is seen as pads. A tab is a player from 0, or `ES_PADS_HOTKEYS`.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text};
use es_utils::keyboard_pads::{self as pads, Assigned, Missing, Pads};
use std::ffi::c_void;

/// `xml`: the answer of `keyboardToPads --get-config`.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pads_new(xml: Text) -> *mut Pads {
    // SAFETY: guaranteed by the caller
    Box::into_raw(Box::new(Pads::read(unsafe { xml.get() })))
}

/// # Safety
/// `pads` comes from `es_pads_new`, and is not used any more.
#[no_mangle]
pub unsafe extern "C" fn es_pads_close(pads: *mut Pads) {
    if !pads.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(pads) });
    }
}

/// Valid until the next change.
#[no_mangle]
pub extern "C" fn es_pads_name(pads: &Pads, tab: usize) -> Text {
    pads.name(tab).into()
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pads_rename(pads: &mut Pads, tab: usize, name: Text) {
    // SAFETY: guaranteed by the caller
    pads.rename(tab, unsafe { name.get() });
}

/// The key that does this, or nothing. Valid until the next change.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pads_key(pads: &Pads, tab: usize, value: Text) -> Text {
    // SAFETY: guaranteed by the caller
    pads.key(tab, unsafe { value.get() }).into()
}

/// Gives a key to a row, or takes it out without a name.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pads_assign(
    pads: &mut Pads,
    tab: usize,
    value: Text,
    name: Text,
) -> Assigned {
    // SAFETY: guaranteed by the caller
    let (value, name) = unsafe { (value.get(), name.get()) };
    pads.assign(tab, value, name)
}

#[repr(C)]
pub struct Button {
    value: Text,
    label: Text,
    picture: Text,
}

/// Gives the rows of a player: the buttons, then what else its keys do, without a label.
///
/// # Safety
/// `add` accepts `context`. It only uses what it gets before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_pads_rows(
    pads: &Pads,
    tab: usize,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, button: &Button),
) {
    let buttons = pads::BUTTONS.iter().map(|button| Button {
        value: button.value.as_bytes().into(),
        label: button.label.as_bytes().into(),
        picture: button.picture.as_bytes().into(),
    });
    let others = pads.others(tab).map(|value| Button {
        value: value.into(),
        label: b"".as_slice().into(),
        picture: b"".as_slice().into(),
    });
    for button in buttons.chain(others) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &button) };
    }
}

/// The name of a hotkey of `batocera-hotkeys`, or an empty text.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pads_hotkey(name: Text) -> Label {
    // SAFETY: guaranteed by the caller
    let label = pads::hotkey(unsafe { name.get() });
    label.map_or_else(Label::empty, Label::from)
}

#[no_mangle]
pub extern "C" fn es_pads_missing(pads: &Pads) -> Missing {
    pads.missing()
}

/// Gives the commands that keep the pads in the file `config`.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pads_commands(
    pads: &Pads,
    config: Text,
    out: *mut c_void,
    add: Append,
) {
    // SAFETY: guaranteed by the caller
    let (config, mut out) = unsafe { (config.get(), sink(out, add)) };
    for command in pads.commands(config) {
        out(&command);
    }
}
