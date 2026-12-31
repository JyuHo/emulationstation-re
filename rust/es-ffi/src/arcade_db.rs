//! What the scraper of `ArcadeDB` reads.

use crate::text::{sink, Append, Text};
use es_utils::arcade_db::{
    check, games, result_media, search_url, MediaSettings as ScraperMediaSettings, Problem,
};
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

#[repr(C)]
pub struct MediaSettings {
    image_source: Text,
    thumb_source: Text,
    logo_source: Text,
    scrape_title_shot: bool,
    scrape_videos: bool,
}

/// # Safety
/// The medias and settings are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_result_media(
    medias: *const Text,
    count: usize,
    settings: &MediaSettings,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, url: Text, format: Text),
) {
    // SAFETY: guaranteed by the caller
    let items = if count == 0 {
        &[]
    } else {
        // SAFETY: the caller gives `count` entries
        unsafe { std::slice::from_raw_parts(medias, count) }
    };
    let mut urls = Vec::with_capacity(items.len());
    for item in items {
        // SAFETY: guaranteed by the caller
        urls.push(unsafe { item.get() });
    }
    // SAFETY: guaranteed by the caller
    let (image_source, thumb_source, logo_source) = unsafe {
        (
            settings.image_source.get(),
            settings.thumb_source.get(),
            settings.logo_source.get(),
        )
    };
    let settings = ScraperMediaSettings {
        image_source,
        thumb_source,
        logo_source,
        scrape_title_shot: settings.scrape_title_shot,
        scrape_videos: settings.scrape_videos,
    };
    for (id, url, format) in result_media(&urls, &settings) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, id as u8, url[..].into(), format[..].into()) }
    }
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_search_url(
    name_override: Text,
    stem: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (name_override, stem, mut out) =
        unsafe { (name_override.get(), stem.get(), sink(out, append)) };
    out(&search_url(name_override, stem));
}
