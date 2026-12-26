//! The matches between two players: their definitions, the code that a friend types, and the referee.

use crate::text::{sink, Append, Text};
use es_utils::online::Key;
use es_utils::versus::{Emulator, Versus};
use es_utils::versus_bridge::Bridge;
use es_utils::versus_files::Problem;
use es_utils::versus_lan;
use es_utils::versus_room::{find, host_name, Code, Prints, Room};
use es_utils::versus_search::{self, Player, Relay, State};
use es_utils::versus_watch::{Messages, Score, Watch};
use std::ffi::{c_void, OsStr};
use std::os::unix::ffi::OsStrExt;
use std::path::{Path, PathBuf};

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
    genre: Text,
    system: Text,
    core: Text,
    /// The name of the archive of the machine, without extension, or nothing
    bios: Text,
    /// The file of the game of a console, that ES knows by its content, or nothing
    cartridge: Text,
    /// Both players are on the same side: nobody wins
    is_coop: bool,
    /// Flycast runs it, and not a core of `RetroArch`
    is_flycast: bool,
}

#[no_mangle]
pub extern "C" fn es_versus_info(versus: &Versus) -> VersusInfo {
    VersusInfo {
        id: versus.id[..].into(),
        name: versus.name[..].into(),
        genre: versus.genre[..].into(),
        system: versus.system[..].into(),
        core: versus.core[..].into(),
        bios: versus.files.bios().into(),
        cartridge: versus
            .cartridge
            .as_ref()
            .map_or(&b""[..], |game| &game.name)
            .into(),
        is_coop: versus.duel.is_none(),
        is_flycast: versus.emulator == Emulator::Flycast,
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

/// What is wrong with the files of the player
#[repr(u8)]
pub enum VersusFiles {
    Right,
    Damaged,
    Different,
    NoBios,
}

/// Checks the file of the game. When it is different, `append` receives the names of what it does not have. `bios` is the folder
/// of the archives of the machines.
///
/// # Safety
/// The texts are valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_check(
    versus: &Versus,
    game: Text,
    bios: Text,
    out: *mut c_void,
    append: Append,
) -> VersusFiles {
    // SAFETY: guaranteed by the caller
    let (game, bios, mut append) = unsafe { (game.get(), bios.get(), sink(out, append)) };
    if let Some(cartridge) = &versus.cartridge {
        if cartridge.is_in(path(game)) {
            return VersusFiles::Right;
        }
        append(&cartridge.name);
        return VersusFiles::Different;
    }
    let bios = path(bios);
    let folders: [PathBuf; 2] = [bios.join(OsStr::from_bytes(&versus.core)), bios.to_owned()];
    match versus.files.check(path(game), &folders) {
        None => VersusFiles::Right,
        Some(Problem::Damaged) => VersusFiles::Damaged,
        Some(Problem::NoBios) => VersusFiles::NoBios,
        Some(Problem::Different(absent)) => {
            absent.iter().for_each(|name| append(name));
            VersusFiles::Different
        }
    }
}

/// Does the host of a match have this game of a console?
#[no_mangle]
pub extern "C" fn es_versus_has_print(versus: &Versus, print: u16) -> bool {
    let cartridge = versus.cartridge.as_ref();
    cartridge.is_some_and(|cartridge| cartridge.has_print(print))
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
    pub game: u16,
    pub core: u16,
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

/// Follows the game that is going to start, for the player on the left when `side` is 0. Gives null when it cannot, or
/// when nobody wins in this game.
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
    let duel = versus.duel.as_ref();
    let watch = duel.and_then(|duel| Watch::start(duel, port, side, messages).ok());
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

/// A relay of `RetroArch`. `ping` is in milliseconds, zero when it does not answer.
#[repr(C)]
pub struct VersusRelay {
    name: Text,
    /// `address|port`
    place: Text,
    ping: u16,
}

/// # Safety
/// The texts of the relays are valid during the whole use of the result.
unsafe fn read_relays(relays: &[VersusRelay]) -> Vec<Relay<'_>> {
    let read = |relay: &VersusRelay| {
        // SAFETY: guaranteed by the caller
        let (name, place) = unsafe { (relay.name.get(), relay.place.get()) };
        Relay {
            name,
            place,
            ping: Some(relay.ping).filter(|ping| *ping != 0),
        }
    };
    relays.iter().map(read).collect()
}

/// Measures the ping to each relay. Takes one to two seconds.
///
/// # Safety
/// `relays` has `count` relays, whose texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_measure(relays: *mut VersusRelay, count: usize) {
    if count == 0 {
        return;
    }
    // SAFETY: guaranteed by the caller
    let relays = unsafe { std::slice::from_raw_parts_mut(relays, count) };
    // SAFETY: guaranteed by the caller
    let mut measured = unsafe { read_relays(relays) };
    versus_search::measure(&mut measured);
    let pings: Vec<_> = measured.iter().map(|relay| relay.ping).collect();
    for (relay, ping) in relays.iter_mut().zip(pings) {
        relay.ping = ping.unwrap_or(0);
    }
}

/// Who looks for an opponent. A wrong key counts as none.
#[repr(C)]
pub struct VersusPlayer {
    pub(crate) name: Text,
    pub(crate) key: Text,
    pub(crate) avatar: Text,
    pub(crate) color: u8,
}

/// What to send to look for an opponent, or nothing when a file cannot be read
///
/// # Safety
/// The texts are valid, `relays` has `count` relays, whose texts are valid too, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_search(
    versus: &Versus,
    player: &VersusPlayer,
    game: Text,
    core: Text,
    relays: *const VersusRelay,
    count: usize,
    out: *mut c_void,
    append: Append,
) {
    let relays = if count == 0 {
        &[]
    } else {
        // SAFETY: guaranteed by the caller
        unsafe { std::slice::from_raw_parts(relays, count) }
    };
    // SAFETY: guaranteed by the caller
    let (relays, key) = unsafe { (read_relays(relays), player.key.get()) };
    // SAFETY: guaranteed by the caller
    let (name, avatar) = unsafe { (player.name.get(), player.avatar.get()) };
    let player = Player {
        name,
        key: Key::read(key),
        avatar,
        color: player.color,
    };
    // SAFETY: guaranteed by the caller
    let (game, core) = unsafe { (path(game.get()), path(core.get())) };
    if let Ok(text) = versus_search::request(&versus.id, &player, game, core, &relays) {
        // SAFETY: guaranteed by the caller
        let mut append = unsafe { sink(out, append) };
        append(&text);
    }
}

/// The ticket that the server gave, or nothing when the answer is wrong
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_ticket(answer: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (answer, mut append) = unsafe { (answer.get(), sink(out, append)) };
    if let Some(ticket) = versus_search::ticket(answer) {
        append(&ticket);
    }
}

/// How many players wait for a game, or -1 when the answer is wrong
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_versus_waiting(answer: Text, versus: &Versus) -> i32 {
    // SAFETY: guaranteed by the caller
    let waiting = versus_search::waiting(unsafe { answer.get() }, &versus.id);
    waiting.map_or(-1, |count| i32::try_from(count).unwrap_or(i32::MAX))
}

/// The texts are only valid during the call
#[repr(C)]
pub struct VersusOpponent {
    name: Text,
    code: Text,
    /// The name of the relay
    relay: Text,
    /// Empty without a profile
    avatar: Text,
    ping: u16,
    color: u8,
    is_host: bool,
}

type SetOpponent = unsafe extern "C" fn(out: *mut c_void, opponent: &VersusOpponent);

#[repr(u8)]
pub enum VersusSearchState {
    Waiting,
    Matched,
    Ready,
    Refused,
    Unknown,
    Wrong,
}

/// What the server says about a search. `set` receives the opponent when there is one.
///
/// # Safety
/// The text is valid and `set` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_versus_search_state(
    answer: Text,
    out: *mut c_void,
    set: SetOpponent,
) -> VersusSearchState {
    // SAFETY: guaranteed by the caller
    match versus_search::state(unsafe { answer.get() }) {
        Some(State::Waiting) => VersusSearchState::Waiting,
        Some(State::Ready) => VersusSearchState::Ready,
        Some(State::Refused) => VersusSearchState::Refused,
        Some(State::Unknown) => VersusSearchState::Unknown,
        Some(State::Matched(opponent)) => {
            let code = opponent.code.text();
            let opponent = VersusOpponent {
                name: opponent.name[..].into(),
                code: code[..].into(),
                relay: opponent.relay[..].into(),
                avatar: opponent.avatar[..].into(),
                ping: opponent.ping,
                color: opponent.color,
                is_host: opponent.is_host,
            };
            // SAFETY: guaranteed by the caller
            unsafe { set(out, &opponent) };
            VersusSearchState::Matched
        }
        None => VersusSearchState::Wrong,
    }
}

pub fn path(name: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(name))
}
