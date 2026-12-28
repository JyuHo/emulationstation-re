//! The controls of the pads, for the launcher.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_launch::gamepad::{self, Input, Kind};
use es_utils::os::OsStringExt;
use std::ffi::c_void;

/// `kind` is the number of `InputBinding::Type` in the launcher.
#[repr(C)]
pub struct PadInput {
    pub name: Text,
    pub kind: i32,
    pub id: i32,
    pub value: i32,
}

/// # Safety
/// The list and its texts are valid during `'a`.
pub unsafe fn inputs<'a>(list: &List<PadInput>) -> Vec<Input<'a>> {
    // SAFETY: guaranteed by the caller
    let items = unsafe { list.get() };
    let convert = |item: &PadInput| Input {
        // SAFETY: guaranteed by the caller
        name: unsafe { item.name.get() },
        kind: match item.kind {
            0 => Kind::Button,
            1 => Kind::Axis,
            2 => Kind::Hat,
            _ => Kind::Key,
        },
        id: item.id,
        value: item.value,
    };
    items.iter().map(convert).collect()
}

/// The number of the control in `PadControl`, or -1.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_control(name: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    gamepad::control(unsafe { name.get() }).map_or(-1, |control| control as i32)
}

/// The number of the control in `PadControl`.
///
/// # Safety
/// The list is valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_hotkey(list: List<PadInput>) -> i32 {
    // SAFETY: guaranteed by the caller
    gamepad::hotkey(&unsafe { inputs(&list) }) as i32
}

/// # Safety
/// The texts and the list are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_sdl_line(
    guid: Text,
    name: Text,
    list: List<PadInput>,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let line = gamepad::sdl_line(guid.get(), name.get(), &inputs(&list));
        sink(out, append)(&line);
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_guid_without_crc(guid: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&gamepad::guid_without_crc(guid.get())) }
}

/// Gives each variable to set as two texts, its name and its value.
///
/// # Safety
/// `append` accepts `out`, and nothing changes the environment during the call.
#[no_mangle]
pub unsafe extern "C" fn es_pad_environment(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    for (name, value) in gamepad::environment(|name| Some(std::env::var_os(name)?.into_vec())) {
        out(name.as_bytes());
        out(value.as_bytes());
    }
}
