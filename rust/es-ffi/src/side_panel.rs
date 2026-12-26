//! The panel shown over a game, the memory it tells, and the order of two lists.

use crate::list::List;
use crate::text::{sink, Append};
use es_utils::list_orders::{self, LobbyGame, SaveState};
use es_utils::memory::{self, Usage};
use es_utils::side_panel::{self, Content, Layout};
use std::ffi::c_void;
use std::path::Path;

#[no_mangle]
pub extern "C" fn es_side_panel_layout(content: &Content) -> Layout {
    side_panel::layout(content)
}

#[no_mangle]
pub extern "C" fn es_memory_of_machine() -> Usage {
    memory::read_machine()
}

#[no_mangle]
pub extern "C" fn es_memory_of_cards() -> Usage {
    memory::read_cards(Path::new("/sys/class/drm"))
}

#[no_mangle]
pub extern "C" fn es_memory_of_nvidia() -> Usage {
    memory::read_nvidia()
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_memory_text(usage: &Usage, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(usage.text().as_bytes()) };
}

type Add = unsafe extern "C" fn(out: *mut c_void, place: usize);

/// Gives the places of the states in the list, in their order.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_save_states_order(states: List<SaveState>, out: *mut c_void, add: Add) {
    // SAFETY: guaranteed by the caller
    for place in list_orders::save_states(unsafe { states.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
}

/// Gives the places of the games in the list, in their order.
///
/// # Safety
/// The list is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_lobby_order(games: List<LobbyGame>, out: *mut c_void, add: Add) {
    // SAFETY: guaranteed by the caller
    for place in list_orders::lobby(unsafe { games.get() }) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, place) };
    }
}
