//! The buttons and axes of the pads, and the pads of the players.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::inputs::{self, Choice, Input, Pad};
use std::ffi::c_void;

/// Whether `used` is the input `mapped`.
#[no_mangle]
pub extern "C" fn es_input_is(mapped: &Input, used: &Input) -> bool {
    mapped.is(used)
}

/// Gives the name in ES of each input of a mapping of SDL, and the names that are not known.
///
/// # Safety
/// The text is valid, `add` and `add_unknown` accept `out`.
#[no_mangle]
pub unsafe extern "C" fn es_inputs_read_sdl(
    mapping: Text,
    is_a_south: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, name: Text, input: Input),
    add_unknown: Append,
) {
    let add = |name: &str, input| {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, name.as_bytes().into(), input) }
    };
    // SAFETY: guaranteed by the caller
    let (mapping, unknown) = unsafe { (mapping.get(), sink(out, add_unknown)) };
    inputs::read_sdl(mapping, is_a_south, add, unknown);
}

/// The new direction of an axis: -1, 0 or 1, or 2 if it is the same.
#[no_mangle]
pub extern "C" fn es_input_axis(value: i32, start: i32, previous: &mut i32) -> i32 {
    inputs::axis_direction(value, start, previous).unwrap_or(2)
}

/// A pad that is plugged in, or the one that a player chose.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct PlayerPad {
    path: Text,
    name: Text,
    guid: Text,
    index: i32,
}

/// Writes in `players` the place in `pads` of the one of each player, or -1.
///
type Give = fn(&[Pad], &[Choice]) -> Vec<Option<usize>>;

/// # Safety
/// The lists and their texts are valid, and `players` has a number for each choice.
unsafe fn give(pads: List<PlayerPad>, choices: List<PlayerPad>, players: *mut i32, give: Give) {
    // SAFETY: guaranteed by the caller
    let (pads, choices) = unsafe { (pads.get(), choices.get()) };
    let texts = |pad: &PlayerPad| {
        // SAFETY: guaranteed by the caller
        unsafe { [pad.path.get(), pad.name.get(), pad.guid.get()] }
    };
    let pads: Vec<Pad> = pads
        .iter()
        .map(|pad| {
            let [path, name, guid] = texts(pad);
            Pad {
                path,
                name,
                guid,
                index: pad.index,
            }
        })
        .collect();
    let choices: Vec<Choice> = choices
        .iter()
        .map(|choice| {
            let [path, name, guid] = texts(choice);
            Choice { path, name, guid }
        })
        .collect();
    for (player, pad) in give(&pads, &choices).into_iter().enumerate() {
        let pad = pad.and_then(|pad| i32::try_from(pad).ok()).unwrap_or(-1);
        // SAFETY: guaranteed by the caller: there is a number for each choice
        unsafe { players.add(player).write(pad) }
    }
}

/// The pad of each player, or -1.
///
/// # Safety
/// The lists and their texts are valid, and `players` has a number for each choice.
#[no_mangle]
pub unsafe extern "C" fn es_inputs_assign(
    pads: List<PlayerPad>,
    choices: List<PlayerPad>,
    players: *mut i32,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give(pads, choices, players, inputs::assign) }
}

/// The one that each player chose, or -1.
///
/// # Safety
/// The lists and their texts are valid, and `players` has a number for each choice.
#[no_mangle]
pub unsafe extern "C" fn es_inputs_chosen(
    pads: List<PlayerPad>,
    choices: List<PlayerPad>,
    players: *mut i32,
) {
    // SAFETY: guaranteed by the caller
    unsafe { give(pads, choices, players, inputs::chosen) }
}
