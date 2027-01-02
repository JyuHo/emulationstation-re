//! The synchronization of the saves and of the saved states with `RomM`.

use crate::list::List;
use crate::romm_server::RommHost;
use crate::state_layouts::Layout;
use crate::text::{sink, Append, Text};
use es_utils::romm_save_files::Game;
use es_utils::romm_save_sync::{self as saves, Check, Outcome};
use std::ffi::c_void;

/// A game of this device that is on the server too, with what `es_savestates.cfg` tells of the emulators of its system
#[repr(C)]
pub struct SaveGame {
    /// On the server
    number: i32,
    path: Text,
    name: Text,
    system: Text,
    emulator: Text,
    core: Text,
    layouts: List<Layout>,
}

impl SaveGame {
    /// # Safety
    /// The texts and the list are valid.
    pub(crate) unsafe fn get(&self) -> Game {
        // SAFETY: guaranteed by the caller
        let text = |text: Text| unsafe { text.get() }.to_vec();
        // SAFETY: guaranteed by the caller
        let layout = |layout: &Layout| unsafe { layout.get() };
        // SAFETY: guaranteed by the caller
        let layouts = unsafe { self.layouts.get() }.iter();
        Game {
            number: self.number,
            path: text(self.path),
            name: text(self.name),
            system: text(self.system),
            emulator: text(self.emulator),
            core: text(self.core),
            layouts: layouts.map(layout).collect(),
        }
    }
}

/// Whether the player wants it, and the device is paired.
#[no_mangle]
pub extern "C" fn es_romm_saves_enabled(host: &RommHost) -> bool {
    saves::is_enabled(host)
}

/// The end of a synchronization
#[repr(C)]
pub struct SaveOutcome {
    /// What to tell the player
    message: Text,
    /// Of the first conflict
    local_date: Text,
    server_date: Text,
    conflicts: i32,
}

/// Synchronizes the saves of a game before it starts, and waits for the end.
///
/// # Safety
/// The game is valid, and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_before_launch(
    host: &RommHost,
    game: &SaveGame,
    out: *mut c_void,
    set: unsafe extern "C" fn(*mut c_void, &SaveOutcome),
) -> Check {
    // SAFETY: guaranteed by the caller
    let (check, outcome) = saves::before_launch(host, unsafe { game.get() });
    let data = SaveOutcome {
        message: outcome.message[..].into(),
        local_date: outcome.conflicts.local_date.as_bytes().into(),
        server_date: outcome.conflicts.server_date[..].into(),
        conflicts: outcome.conflicts.count,
    };
    // SAFETY: guaranteed by the caller
    unsafe { set(out, &data) };
    check
}

/// Gives the message of an outcome.
///
/// # Safety
/// `append` accepts `out`.
unsafe fn finish(outcome: &Outcome, out: *mut c_void, append: Append) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&outcome.message) };
    outcome.is_done
}

/// Does what the player chose for the saves of a game that changed on both sides. False with what is wrong.
///
/// # Safety
/// The game is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_resolve(
    host: &RommHost,
    game: &SaveGame,
    uses_server: bool,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let outcome = saves::resolve(host, unsafe { game.get() }, uses_server);
    // SAFETY: guaranteed by the caller
    unsafe { finish(&outcome, out, append) }
}

/// Synchronizes the saves of a game that ended, in another thread.
///
/// # Safety
/// The game is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_after_game(host: &'static RommHost, game: &SaveGame) {
    // SAFETY: guaranteed by the caller
    saves::after_game(host, unsafe { game.get() });
}

/// Synchronizes the saves of all the games, and waits for the end. False with what is wrong.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_sync_all(
    host: &RommHost,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { finish(&saves::all(host), out, append) }
}

#[no_mangle]
pub extern "C" fn es_romm_saves_sync_all_in_background(host: &'static RommHost) {
    saves::all_in_background(host);
}

/// Stops what is being synchronized, and waits for its end.
#[no_mangle]
pub extern "C" fn es_romm_saves_stop() {
    saves::stop();
}

/// The end of the last synchronization.
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_status(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&saves::status()) };
}

/// The next launch of a game does not synchronize it again.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_mark_checked(game: Text) {
    // SAFETY: guaranteed by the caller
    saves::mark_checked(unsafe { game.get() });
}

/// Whether it was marked. Only once.
///
/// # Safety
/// The path is valid.
#[no_mangle]
pub unsafe extern "C" fn es_romm_saves_take_checked(game: Text) -> bool {
    // SAFETY: guaranteed by the caller
    saves::take_checked(unsafe { game.get() })
}
