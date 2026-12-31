//! What the scraper of `IGDB` reads.

use crate::text::{sink, Append, Text};
use es_utils::igdb::{check, games, result_fields, result_media, token, Problem};
use std::ffi::c_void;

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_igdb_token(json: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&token(json.get())) }
}

/// 0 for a right answer, 1 when it cannot be read (`append` receives why), 2 without games.
///
/// # Safety
/// The text is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_igdb_check(json: Text, error: *mut c_void, append: Append) -> u8 {
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(error, append)) };
    match check(json) {
        Ok(()) => 0,
        Err(Problem::Unreadable(message)) => {
            error(message.as_bytes());
            1
        }
        Err(Problem::NoGames) => 2,
    }
}

/// The texts are only valid during the call that gives the game.
#[repr(C)]
pub struct Game {
    name: Text,
    description: Text,
    developer: Text,
    publisher: Text,
    cover: Text,
    screenshot: Text,
    fan_art: Text,
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_igdb_games(
    json: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
) {
    // SAFETY: guaranteed by the caller
    for game in games(unsafe { json.get() }) {
        let text = |text: &[u8]| text.into();
        let game = Game {
            name: text(&game.name),
            description: text(&game.description),
            developer: text(&game.developer),
            publisher: text(&game.publisher),
            cover: text(&game.cover),
            screenshot: text(&game.screenshot),
            fan_art: text(&game.fan_art),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &game) }
    }
}

/// `id` is a MetaDataId.
///
/// # Safety
/// The game is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_igdb_result_fields(
    game: &Game,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let (name, description, developer, publisher) = unsafe {
        (
            game.name.get(),
            game.description.get(),
            game.developer.get(),
            game.publisher.get(),
        )
    };
    for (id, value) in result_fields(name, description, developer, publisher) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, id as u8, value.into()) }
    }
}

/// `id` is a MetaDataId.
///
/// # Safety
/// The game is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_igdb_result_media(
    game: &Game,
    scrape_fanart: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, url: Text),
) {
    // SAFETY: guaranteed by the caller
    let (cover, screenshot, fan_art) =
        unsafe { (game.cover.get(), game.screenshot.get(), game.fan_art.get()) };
    for (id, url) in result_media(cover, screenshot, fan_art, scrape_fanart) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, id as u8, url.into()) }
    }
}
