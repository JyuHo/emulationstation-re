//! The synchronization of the saves with `RomM`.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::romm_sync::{self, Local, Policy, Step};
use std::ffi::c_void;

/// A save or a saved state on this device
#[repr(C)]
pub struct LocalSave {
    game: i32,
    file_name: Text,
    slot: Text,
    emulator: Text,
    hash: Text,
    updated_at: Text,
    size: i64,
}

/// The request that asks the server what to do.
///
/// # Safety
/// The texts and the lists are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_request(
    device: Text,
    saves: List<LocalSave>,
    games: List<i32>,
    emulators: Texts,
    out: *mut c_void,
    append: Append,
) {
    let local = |save: &LocalSave| {
        // SAFETY: guaranteed by the caller
        unsafe {
            Local {
                game: save.game,
                file_name: save.file_name.get(),
                slot: save.slot.get(),
                emulator: save.emulator.get(),
                hash: save.hash.get(),
                updated_at: save.updated_at.get(),
                size: save.size,
            }
        }
    };
    // SAFETY: guaranteed by the caller
    let (device, saves, games) = unsafe { (device.get(), saves.get(), games.get()) };
    // SAFETY: guaranteed by the caller
    let (emulators, mut out) = unsafe { (emulators.get(), sink(out, append)) };
    let saves: Vec<_> = saves.iter().map(local).collect();
    out(&romm_sync::request(device, &saves, games, &emulators));
}

/// What to do of an answer of the server. A policy that is not known lets the user choose.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_sync_step(
    action: Text,
    slot: Text,
    policy: u8,
    is_here: bool,
    has_place: bool,
) -> Step {
    let policy = match policy {
        1 => Policy::KeepLocal,
        2 => Policy::UseServer,
        _ => Policy::Skip,
    };
    // SAFETY: guaranteed by the caller
    let (action, slot) = unsafe { (action.get(), slot.get()) };
    romm_sync::step(action, slot, policy, is_here, has_place)
}
