//! The pads while a game runs, and the keys that they give to an emulator.

use crate::gamepad::PadInput;
use crate::keyboard::{read_all, MappingData};
use crate::list::List;
use crate::text::Text;
use es_utils::game_pads::{find, Binding, Kind, Pad};
use es_utils::pad_to_key::{Event, Input, PadToKey};
use std::ffi::c_void;

/// `EsGamePad` of `es_rust_game_pads.h`.
#[repr(C)]
pub struct GamePad {
    path: Text,
    guid: Text,
}

/// `EsPadEvent`.
#[repr(C)]
pub struct PadEvent {
    kind: u8,
    x: i32,
    y: i32,
}

impl From<Event> for PadEvent {
    fn from(event: Event) -> Self {
        let (kind, x, y) = match event {
            Event::Key { code, is_pressed } => (0, code.into(), is_pressed.into()),
            Event::Button { code, is_pressed } => (1, code.into(), is_pressed.into()),
            Event::Move { x, y } => (2, x, y),
        };
        PadEvent { kind, x, y }
    }
}

type State = unsafe extern "C" fn(context: *mut c_void, pad: usize, kind: i32, id: i32) -> i32;
type Send = unsafe extern "C" fn(context: *mut c_void, event: &PadEvent);

/// # Safety
/// The texts are valid during `'a`.
unsafe fn pad<'a>(pad: &GamePad) -> Pad<'a> {
    // SAFETY: guaranteed by the caller
    let (path, guid) = unsafe { (pad.path.get(), pad.guid.get()) };
    Pad { path, guid }
}

/// The place of a pad of ES among those that are connected, or -1.
///
/// # Safety
/// The texts and the list are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_pad_find(
    wanted: &GamePad,
    place: i32,
    connected: List<GamePad>,
    in_any_place: bool,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let (wanted, connected) = unsafe { (pad(wanted), connected.get()) };
    // SAFETY: guaranteed by the caller
    let connected: Vec<_> = connected.iter().map(|item| unsafe { pad(item) }).collect();
    let found = find(wanted, place, &connected, in_any_place);
    found.and_then(|at| i32::try_from(at).ok()).unwrap_or(-1)
}

#[no_mangle]
pub extern "C" fn es_game_pad_is_pressed(kind: i32, value: i32, state: i32) -> bool {
    let kind = Kind::from_number(kind);
    Binding { kind, id: 0, value }.is_pressed(state)
}

#[no_mangle]
pub extern "C" fn es_pad_keys_new() -> *mut PadToKey {
    Box::into_raw(Box::default())
}

/// # Safety
/// `keys` comes from `es_pad_keys_new` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_pad_keys_close(keys: *mut PadToKey) {
    if !keys.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(keys) });
    }
}

/// Adds the pad of the player of these mappings. False if they give nothing to do.
///
/// # Safety
/// The lists and their texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_pad_keys_add(
    keys: &mut PadToKey,
    mappings: List<MappingData>,
    inputs: List<PadInput>,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (players, inputs) = unsafe { (read_all(&mappings), inputs.get()) };
    let input = |input: &PadInput| Input {
        // SAFETY: guaranteed by the caller
        name: unsafe { input.name.get() },
        binding: Binding {
            kind: Kind::from_number(input.kind),
            id: input.id,
            value: input.value,
        },
    };
    let inputs: Vec<_> = inputs.iter().map(input).collect();
    keys.add(&players.concat(), &inputs)
}

/// Gives the keys that can be pressed. Returns whether the mouse is used too.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_keys_used(
    keys: &PadToKey,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, code: i32),
) -> bool {
    for code in keys.keys() {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, code.into()) };
    }
    keys.has_mouse()
}

/// How many actions there are, and how many sticks move the mouse.
#[no_mangle]
pub extern "C" fn es_pad_keys_count(keys: &PadToKey, sticks: &mut usize) -> usize {
    let (actions, count) = keys.counts();
    *sticks = count;
    actions
}

/// Reads the pads, and gives what changes.
///
/// # Safety
/// `state` and `send` accept `context`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_keys_poll(
    keys: &mut PadToKey,
    context: *mut c_void,
    state: State,
    send: Send,
) {
    keys.poll(
        // SAFETY: guaranteed by the caller
        |pad, kind, id| unsafe { state(context, pad, kind as i32, id) },
        // SAFETY: guaranteed by the caller
        |event| unsafe { send(context, &event.into()) },
    );
}

/// Releases the keys that are still held.
///
/// # Safety
/// `send` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_pad_keys_stop(keys: &mut PadToKey, context: *mut c_void, send: Send) {
    // SAFETY: guaranteed by the caller
    keys.stop(|event| unsafe { send(context, &event.into()) });
}

/// Whether the virtual devices can replay the mappings.
#[no_mangle]
pub extern "C" fn es_pad_keys_enabled(has_keyboard: bool, has_mouse: bool, has_pads: bool) -> bool {
    es_utils::pad_to_key::enabled(has_keyboard, has_mouse, has_pads)
}
