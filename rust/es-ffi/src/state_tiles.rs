//! The window of the save states of a game.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::state_tiles::{self, SaveState, Tile};
use std::ffi::c_void;

/// Gives the tiles of the window, in their order.
///
/// # Safety
/// The list is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_state_tiles(
    states: List<SaveState>,
    has_auto_save: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(context: *mut c_void, tile: Tile),
) {
    // SAFETY: guaranteed by the caller
    for tile in state_tiles::tiles(unsafe { states.get() }, has_auto_save) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, tile) };
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_state_tile_emulator(
    emulator: Text,
    core: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (emulator, core, mut out) = unsafe { (emulator.get(), core.get(), sink(out, append)) };
    out(&state_tiles::emulator_name(emulator, core));
}
