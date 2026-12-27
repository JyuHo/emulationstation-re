//! What the scraper of `HfsDB` reads.

use crate::text::{sink, Append, Text};
use es_utils::hfs_db::{check, games, token, Problem};
use std::ffi::c_void;

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_token(json: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&token(json.get())) }
}

/// 0 for a right answer, 1 when it cannot be read (`append` receives why), 2 without games, 3 with wrong ones.
///
/// # Safety
/// The text is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_check(json: Text, error: *mut c_void, append: Append) -> u8 {
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(error, append)) };
    match check(json) {
        Ok(()) => 0,
        Err(Problem::Unreadable(message)) => {
            error(message.as_bytes());
            1
        }
        Err(Problem::NoGames) => 2,
        Err(Problem::WrongGames) => 3,
    }
}

/// The texts are only valid during the call that gives the game.
#[repr(C)]
pub struct Game {
    /// Negative when it is not known
    system: i32,
    name: Text,
    description: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    players: Text,
    release_dates: [Text; 4],
    medias: [Text; 10],
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_games(
    json: Text,
    language: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
) {
    // SAFETY: guaranteed by the caller
    let (json, language) = unsafe { (json.get(), language.get()) };
    for game in games(json, &String::from_utf8_lossy(language)) {
        let text = |text: &Vec<u8>| text[..].into();
        let game = Game {
            system: game.system.unwrap_or(-1),
            name: text(&game.name),
            description: text(&game.description),
            developer: text(&game.developer),
            publisher: text(&game.publisher),
            genre: text(&game.genre),
            players: text(&game.players),
            release_dates: game.release_dates.each_ref().map(text),
            medias: game.medias.each_ref().map(text),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &game) }
    }
}
