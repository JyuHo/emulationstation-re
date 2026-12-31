//! The files that give keys of the keyboard to the buttons of a pad.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::keyboard::{self, Mapping, Players};
use std::collections::BTreeSet;
use std::ffi::c_void;

#[repr(C)]
pub struct MappingData {
    /// From 0
    player: usize,
    triggers: Texts,
    kind: Text,
    mode: Text,
    targets: Texts,
    description: Text,
}

pub type AddMapping = unsafe extern "C" fn(out: *mut c_void, mapping: &MappingData);

fn views(texts: &BTreeSet<Vec<u8>>) -> Vec<Text> {
    texts.iter().map(|text| text.as_slice().into()).collect()
}

/// # Safety
/// The texts are valid.
pub unsafe fn set(texts: &Texts) -> BTreeSet<Vec<u8>> {
    // SAFETY: guaranteed by the caller
    let texts = unsafe { texts.get() };
    texts.into_iter().map(<[u8]>::to_vec).collect()
}

/// # Safety
/// `add` accepts `out`.
pub unsafe fn give(players: &Players, out: *mut c_void, add: AddMapping) {
    for (player, mappings) in players.iter().enumerate() {
        for mapping in mappings {
            let (triggers, targets) = (views(&mapping.triggers), views(&mapping.targets));
            let data = MappingData {
                player,
                triggers: triggers.as_slice().into(),
                kind: mapping.kind.as_slice().into(),
                mode: mapping.mode.as_slice().into(),
                targets: targets.as_slice().into(),
                description: mapping.description.as_slice().into(),
            };
            // SAFETY: guaranteed by the caller; `add` copies the texts
            unsafe { add(out, &data) }
        }
    }
}

/// # Safety
/// The list and its texts are valid.
pub unsafe fn read_all(mappings: &List<MappingData>) -> Players {
    let mut players = Players::new();
    // SAFETY: guaranteed by the caller
    for data in unsafe { mappings.get() } {
        // SAFETY: guaranteed by the caller
        let mapping = unsafe {
            Mapping {
                triggers: set(&data.triggers),
                kind: data.kind.get().to_vec(),
                mode: data.mode.get().to_vec(),
                targets: set(&data.targets),
                description: data.description.get().to_vec(),
            }
        };
        if players.len() <= data.player {
            players.resize(data.player + 1, Vec::new());
        }
        players[data.player].push(mapping);
    }
    players
}

/// Gives what is in a `.keys` file. Returns how many players it has, or 0 if it is not JSON.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_read(text: Text, out: *mut c_void, add: AddMapping) -> usize {
    // SAFETY: guaranteed by the caller
    let players = keyboard::read(unsafe { text.get() }).unwrap_or_default();
    // SAFETY: guaranteed by the caller
    unsafe { give(&players, out, add) }
    players.len()
}

/// Gives what is in a `.p2k` file. Returns how many players it has.
///
/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_read_old(
    text: Text,
    out: *mut c_void,
    add: AddMapping,
) -> usize {
    // SAFETY: guaranteed by the caller
    let players = keyboard::read_old(unsafe { text.get() });
    // SAFETY: guaranteed by the caller
    unsafe { give(&players, out, add) }
    players.len()
}

/// Gives the text of a `.keys` file.
///
/// # Safety
/// The list and its texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_write(
    mappings: List<MappingData>,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let players = unsafe { read_all(&mappings) };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&keyboard::write(&players)) }
}

/// Gives the keys as the menus show them.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_describe(
    kind: Text,
    targets: Texts,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&keyboard::describe(kind.get(), &set(&targets))) }
}

/// Whether the mappings have at least one complete action.
///
/// # Safety
/// The list and its texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_is_valid(mappings: List<MappingData>) -> bool {
    // SAFETY: guaranteed by the caller
    let players = unsafe { read_all(&mappings) };
    keyboard::is_valid(&players)
}

/// Gives the stick that moves the mouse among the mappings, if there is one.
///
/// # Safety
/// The list and its texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_keyboard_mouse_mapping(
    mappings: List<MappingData>,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let players = unsafe { read_all(&mappings) };
    let found = players
        .first()
        .and_then(|player| keyboard::mouse_mapping(player));
    if let Some(stick) = found {
        // SAFETY: guaranteed by the caller
        unsafe { sink(out, append)(stick) }
    }
    found.is_some()
}
