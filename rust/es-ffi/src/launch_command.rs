//! The command that starts a game, and what is kept after it.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::launch_command::{find_again, played, Chosen, Launch, Online};
use std::ffi::c_void;

/// `EsLaunchCommand` of `es_rust_launch_command.h`.
#[repr(C)]
pub struct LaunchData {
    command: Text,
    system: Text,
    system_name: Text,
    emulator: Text,
    core: Text,
    is_core_forced: bool,
    rom: Text,
    rom_raw: Text,
    basename: Text,
    game_name: Text,
    game_info: Text,
    /// Null: they are not in the command
    controllers: Option<&'static Text>,
    adds_online: bool,
    monitor: i32,
    /// 0: no, 1: joins, 2: hosts, 3: only looks. The numbers of `NetPlayMode`
    online: i32,
    port: i32,
    address: Text,
    session: Text,
    password: Text,
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_launch_command(launch: &LaunchData, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (get, mut out) = unsafe { (|text: &Text| text.get(), sink(out, append)) };
    let online = match launch.online {
        1 | 3 => Online::Join {
            is_spectator: launch.online == 3,
            port: launch.port,
            address: get(&launch.address),
            session: get(&launch.session),
            password: get(&launch.password),
        },
        2 => Online::Host,
        _ => Online::No,
    };
    let launch = Launch {
        command: get(&launch.command),
        system: get(&launch.system),
        system_name: get(&launch.system_name),
        emulator: get(&launch.emulator),
        core: get(&launch.core),
        is_core_forced: launch.is_core_forced,
        rom: get(&launch.rom),
        rom_raw: get(&launch.rom_raw),
        basename: get(&launch.basename),
        game_name: get(&launch.game_name),
        game_info: get(&launch.game_info),
        controllers: launch.controllers.map(get),
        adds_online: launch.adds_online,
        online,
        monitor: launch.monitor,
    };
    out(&launch.command());
}

/// The new number of times, from what the list has. `total` becomes the new time in seconds, or -1 if the game was too
/// short to count it.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_game_played(
    times: Text,
    seconds: Text,
    session: i64,
    total: &mut i64,
) -> i32 {
    // SAFETY: guaranteed by the caller
    let after = unsafe { played(times.get(), seconds.get(), session) };
    *total = after.total.unwrap_or(-1);
    after.times
}

/// `EsChosenState`.
#[repr(C)]
pub struct ChosenState {
    file: Text,
    date: i64,
    slot: i32,
}

impl ChosenState {
    /// # Safety
    /// The text is valid during `'a`.
    unsafe fn get<'a>(&self) -> Chosen<'a> {
        Chosen {
            // SAFETY: guaranteed by the caller
            file: unsafe { self.file.get() },
            date: self.date,
            slot: self.slot,
        }
    }
}

/// The place of a state among those that are there after the game, or -1.
///
/// # Safety
/// The list and its texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_state_find_again(
    states: List<ChosenState>,
    chosen: &ChosenState,
) -> i64 {
    // SAFETY: guaranteed by the caller
    let (states, chosen) = unsafe { (states.get(), chosen.get()) };
    // SAFETY: guaranteed by the caller
    let states: Vec<_> = states.iter().map(|state| unsafe { state.get() }).collect();
    find_again(&states, chosen).map_or(-1, |place| place as i64)
}
