//! What the scraper of `ArcadeDB` reads.

use crate::text::{sink, Append, Text};
use es_utils::arcade_db::{check, games, Problem};
use std::ffi::c_void;

/// 0 for a right answer, 1 when it cannot be read (`append` receives why), 2 when it is too old, 3 without games.
///
/// # Safety
/// The text is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_check(json: Text, error: *mut c_void, append: Append) -> u8 {
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(error, append)) };
    match check(json) {
        Ok(()) => 0,
        Err(Problem::Unreadable(message)) => {
            error(message.as_bytes());
            1
        }
        Err(Problem::WrongRelease) => 2,
        Err(Problem::NoGames) => 3,
    }
}

/// The texts are only valid during the call that gives the game.
#[repr(C)]
pub struct Game {
    name: Text,
    description: Text,
    year: Text,
    manufacturer: Text,
    genre: Text,
    players: Text,
    medias: [Text; 5],
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_games(
    json: Text,
    prefers_short_names: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
) {
    // SAFETY: guaranteed by the caller
    for game in games(unsafe { json.get() }, prefers_short_names) {
        let text = |text: &Vec<u8>| text[..].into();
        let game = Game {
            name: text(&game.name),
            description: text(&game.description),
            year: text(&game.year),
            manufacturer: text(&game.manufacturer),
            genre: text(&game.genre),
            players: game.players.as_bytes().into(),
            medias: game.medias.each_ref().map(text),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &game) }
    }
}
