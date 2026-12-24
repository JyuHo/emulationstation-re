//! The matches between two players: their definitions, the code that a friend types, and the referee.

use crate::text::{sink, Append, Text};
use es_utils::versus::Versus;
use es_utils::versus_bridge::Bridge;
use es_utils::versus_lan;
use es_utils::versus_room::{find, host_name, Code, Prints, Room};
use es_utils::versus_watch::{Messages, Score, Watch};
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// Gives null when it is wrong, and `append` receives why. C++ closes it with `es_versus_close`.
///
/// # Safety
/// The text is valid and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_read(
    json: Text,
    error: *mut c_void,
    append: Append,
) -> *mut Versus {
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(error, append)) };
    match Versus::read(json) {
        Ok(versus) => Box::into_raw(Box::new(versus)),
        Err(why) => {
            error(why.as_bytes());
            std::ptr::null_mut()
        }
    }
}

/// # Safety
/// `versus` comes from `es_versus_read` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close(versus: *mut Versus) {
    if !versus.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(versus) });
    }
}

/// The texts are valid until the definition is closed.
#[repr(C)]
pub struct VersusInfo {
    id: Text,
    name: Text,
    system: Text,
    core: Text,
}

#[no_mangle]
pub extern "C" fn es_versus_info(versus: &Versus) -> VersusInfo {
    VersusInfo {
        id: versus.id[..].into(),
        name: versus.name[..].into(),
        system: versus.system[..].into(),
        core: versus.core[..].into(),
    }
}

/// The names of the files of the game
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_games(versus: &Versus, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    versus.games.iter().for_each(|game| append(game));
}

/// A new code, or nothing when the system gives no random number
///
/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_new_code(out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let mut append = unsafe { sink(out, append) };
    if let Ok(code) = Code::random() {
        append(&code.text());
    }
}

/// The code that was typed, as it must be written, then its password. Nothing when it is not a code.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_read_code(typed: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (typed, mut append) = unsafe { (typed.get(), sink(out, append)) };
    if let Some(code) = Code::read(typed) {
        append(&code.text());
        append(code.password());
    }
}

/// The short sums of the game and of the core. False when one cannot be read.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_prints(game: Text, core: Text, prints: &mut FilePrints) -> bool {
    // SAFETY: guaranteed by the caller
    let (game, core) = unsafe { (path(game.get()), path(core.get())) };
    let Ok(sums) = Prints::of_files(game, core) else {
        return false;
    };
    *prints = sums.into();
    true
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct FilePrints {
    game: u16,
    core: u16,
}

impl From<Prints> for FilePrints {
    fn from(Prints { game, core }: Prints) -> Self {
        FilePrints { game, core }
    }
}

/// The name that the host has in the lobby
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_host_name(
    player: Text,
    code: Text,
    prints: FilePrints,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (player, code, mut append) = unsafe { (player.get(), code.get(), sink(out, append)) };
    let FilePrints { game, core } = prints;
    if let Some(code) = Code::read(code) {
        append(&host_name(player, &code, Prints { game, core }));
    }
}

/// The texts are only valid during the call that gives it.
#[repr(C)]
pub struct RoomInfo {
    host: Text,
    game: Text,
    address: Text,
    session: Text,
    port: u16,
    prints: FilePrints,
}

type AddRoom = unsafe extern "C" fn(out: *mut c_void, room: &RoomInfo);

/// # Safety
/// `add` accepts `out`.
unsafe fn give(room: Option<Room>, out: *mut c_void, add: AddRoom) {
    let Some(room) = room else {
        return;
    };
    let info = RoomInfo {
        host: room.host[..].into(),
        game: room.game[..].into(),
        address: room.address[..].into(),
        session: room.session[..].into(),
        port: room.port,
        prints: room.prints.into(),
    };
    // SAFETY: guaranteed by the caller; `add` copies the texts
    unsafe { add(out, &info) }
}

/// Looks for the match of this code in the list of the lobby. False when the list cannot be read.
///
/// # Safety
/// The texts are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_find(
    lobby: Text,
    code: Text,
    out: *mut c_void,
    add: AddRoom,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (lobby, code) = unsafe { (lobby.get(), code.get()) };
    let Some(code) = Code::read(code) else {
        return true;
    };
    let room = find(lobby, &code);
    let read = room.is_ok();
    // SAFETY: guaranteed by the caller
    unsafe { give(room.unwrap_or_default(), out, add) }
    read
}

/// Looks for it on the local network, for about one second
///
/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_find_near(code: Text, out: *mut c_void, add: AddRoom) {
    // SAFETY: guaranteed by the caller
    let code = Code::read(unsafe { code.get() });
    let room = code.and_then(|code| versus_lan::find(&code).ok().flatten());
    // SAFETY: guaranteed by the caller
    unsafe { give(room, out, add) }
}

/// Follows the game that is going to start, for the player on the left when `side` is 0. Gives null when it cannot.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_watch(
    versus: &Versus,
    port: u16,
    side: usize,
    started: Text,
    won: Text,
    lost: Text,
    draw: Text,
) -> *mut Watch {
    // SAFETY: guaranteed by the caller
    let messages = unsafe {
        Messages {
            started: started.get().to_vec(),
            won: won.get().to_vec(),
            lost: lost.get().to_vec(),
            draw: draw.get().to_vec(),
        }
    };
    let watch = Watch::start(versus, port, side, messages);
    watch.map_or(std::ptr::null_mut(), |watch| Box::into_raw(Box::new(watch)))
}

#[repr(C)]
pub struct VersusScore {
    won: usize,
    lost: usize,
    drawn: usize,
    abandoned: usize,
}

/// Ends what `es_versus_watch` started
///
/// # Safety
/// `watch` comes from `es_versus_watch` and is not used afterwards.
#[no_mangle]
pub unsafe extern "C" fn es_versus_finish(watch: *mut Watch) -> VersusScore {
    // SAFETY: guaranteed by the caller
    let watch = unsafe { Box::from_raw(watch) };
    let Score {
        won,
        lost,
        drawn,
        abandoned,
    } = watch.finish();
    VersusScore {
        won,
        lost,
        drawn,
        abandoned,
    }
}

/// Opens the way to the match of a friend, and `port` receives where `RetroArch` must go on this computer. Gives null when
/// it cannot.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_open_bridge(
    address: Text,
    host_port: u16,
    relay: bool,
    password: Text,
    port: &mut u16,
) -> *mut Bridge {
    // SAFETY: guaranteed by the caller
    let (address, password) = unsafe { (address.get(), password.get()) };
    Bridge::open(address, host_port, relay, password).map_or(std::ptr::null_mut(), |bridge| {
        *port = bridge.port();
        Box::into_raw(Box::new(bridge))
    })
}

/// # Safety
/// `bridge` comes from `es_versus_open_bridge` and is not used afterwards, or is null.
#[no_mangle]
pub unsafe extern "C" fn es_versus_close_bridge(bridge: *mut Bridge) {
    if !bridge.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(bridge) });
    }
}

fn path(name: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(name))
}
