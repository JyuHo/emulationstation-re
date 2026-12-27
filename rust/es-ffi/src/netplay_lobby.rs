//! The page of the NetPlay games.

use crate::list::List;
use crate::settings_page::Label;
use crate::text::Text;
use es_utils::netplay_lobby::{self as lobby, Found, Row};
use std::ffi::c_void;

#[repr(C)]
pub struct Game {
    name: Text,
    user: Text,
    country: Text,
    frontend: Text,
    core: Text,
    version: Text,
    crc: Text,
    ip: Text,
    session: Text,
    port: i32,
    has_password: bool,
    has_watch_password: bool,
}

impl From<&lobby::Game> for Game {
    fn from(game: &lobby::Game) -> Self {
        Self {
            name: game.name.as_slice().into(),
            user: game.user.as_slice().into(),
            country: game.country.as_slice().into(),
            frontend: game.frontend.as_slice().into(),
            core: game.core.as_slice().into(),
            version: game.version.as_slice().into(),
            crc: game.crc.as_slice().into(),
            ip: game.ip.as_slice().into(),
            session: game.session.as_slice().into(),
            port: game.port,
            has_password: game.has_password,
            has_watch_password: game.has_watch_password,
        }
    }
}

type AddGame = unsafe extern "C" fn(context: *mut c_void, game: &Game);

/// Gives the games of the lobby. False if it is not a list.
///
/// # Safety
/// The text is valid, and `add` accepts `context`. It only uses what it gets before it returns.
#[no_mangle]
pub unsafe extern "C" fn es_lobby_read(
    json: Text,
    only_relay: bool,
    context: *mut c_void,
    add: AddGame,
) -> bool {
    // SAFETY: guaranteed by the caller
    let games = lobby::read(unsafe { json.get() }, only_relay);
    for game in games.iter().flatten() {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &game.into()) };
    }
    games.is_some()
}

/// Gives the game of a computer of the local network, if the packet is its answer.
///
/// # Safety
/// As `es_lobby_read`.
#[no_mangle]
pub unsafe extern "C" fn es_lobby_answer(
    packet: Text,
    ip: Text,
    context: *mut c_void,
    add: AddGame,
) {
    // SAFETY: guaranteed by the caller
    let (packet, ip) = unsafe { (packet.get(), ip.get()) };
    if let Some(game) = lobby::answer(packet, ip) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &(&game).into()) };
    }
}

/// Gives the rows of the page: the name of a group, or an empty name and the place of a game.
///
/// # Safety
/// The list is valid, and `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_lobby_rows(
    games: List<Found>,
    shows_missing: bool,
    context: *mut c_void,
    add: unsafe extern "C" fn(context: *mut c_void, group: Label, place: usize),
) {
    // SAFETY: guaranteed by the caller
    for row in lobby::rows(unsafe { games.get() }, shows_missing) {
        let (group, place) = match row {
            Row::Group(name) => (name.into(), 0),
            Row::Game(place) => (Label::empty(), place),
        };
        // SAFETY: guaranteed by the caller
        unsafe { add(context, group, place) };
    }
}

/// What the page says of the file of a game that is here. `sign` gets a constant.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_lobby_file(found: Found, crc: Text, sign: &mut Text) -> Label {
    // SAFETY: guaranteed by the caller
    let (icon, text) = lobby::file_status(found, unsafe { crc.get() });
    *sign = icon.as_bytes().into();
    text.into()
}
