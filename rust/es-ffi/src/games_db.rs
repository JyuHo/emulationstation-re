//! What the scraper of `TheGamesDB` reads.

use crate::text::{sink, Append, Text};
use es_utils::games_db::{
    check, games, ids, images, refusal, result_media, Kind, MediaSettings as ScraperMediaSettings,
    Names, Problem,
};
use std::ffi::c_void;

#[no_mangle]
pub extern "C" fn es_games_db_names_new() -> *mut Names {
    Box::into_raw(Box::default())
}

/// # Safety
/// The names come from `es_games_db_names_new`, and are not used any more.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_names_close(names: *mut Names) {
    if !names.is_null() {
        // SAFETY: guaranteed by the caller
        drop(unsafe { Box::from_raw(names) });
    }
}

/// `kind` is 0 for the developers, 1 for the publishers, 2 for the genres. If it fails, `append` receives why.
///
/// # Safety
/// The text is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_names_read(
    names: &mut Names,
    kind: u8,
    json: Text,
    error: *mut c_void,
    append: Append,
) -> bool {
    let kind = match kind {
        0 => Kind::Developers,
        1 => Kind::Publishers,
        _ => Kind::Genres,
    };
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(error, append)) };
    let result = names.read(kind, json);
    result.map_err(|message| error(message.as_bytes())).is_ok()
}

#[no_mangle]
pub extern "C" fn es_games_db_names_is_complete(names: &Names) -> bool {
    names.is_complete()
}

/// 0 for a right answer, 1 when it cannot be read (`append` receives why), 2 without games, 3 without covers.
///
/// # Safety
/// The text is valid, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_check(json: Text, error: *mut c_void, append: Append) -> u8 {
    // SAFETY: guaranteed by the caller
    let (json, mut error) = unsafe { (json.get(), sink(error, append)) };
    match check(json) {
        Ok(()) => 0,
        Err(Problem::Unreadable(message)) => {
            error(message.as_bytes());
            1
        }
        Err(Problem::NoGames) => 2,
        Err(Problem::NoCovers) => 3,
    }
}

/// `append` receives why the site refuses to answer, if it does.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_refusal(json: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (json, mut out) = unsafe { (json.get(), sink(out, append)) };
    if let Some(text) = refusal(json) {
        out(&text);
    }
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_ids(
    json: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, ids: *const i32, count: usize),
) {
    // SAFETY: guaranteed by the caller; `add` copies the numbers
    unsafe {
        let ids = ids(json.get());
        add(out, ids.as_ptr(), ids.len());
    }
}

/// The texts are only valid during the call that gives the game.
#[repr(C)]
pub struct Game {
    id: i32,
    name: Text,
    description: Text,
    release_date: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    players: Text,
    cover: Text,
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_games(
    json: Text,
    names: &Names,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
) {
    // SAFETY: guaranteed by the caller
    for game in games(unsafe { json.get() }, names) {
        let text = |text: &[u8]| text.into();
        let game = Game {
            id: game.id,
            name: text(&game.name),
            description: text(&game.description),
            release_date: text(&game.release_date),
            developer: text(&game.developer),
            publisher: text(&game.publisher),
            genre: text(&game.genre),
            players: text(game.players.as_bytes()),
            cover: text(&game.cover),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &game) }
    }
}

/// # Safety
/// The text is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_images(
    json: Text,
    id: i32,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, kind: Text, address: Text),
) {
    // SAFETY: guaranteed by the caller
    for (kind, address) in images(unsafe { json.get() }, id) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, kind[..].into(), address[..].into()) }
    }
}

#[repr(C)]
pub struct Media {
    kind: Text,
    url: Text,
}

#[repr(C)]
pub struct MediaSettings {
    image_source: Text,
    thumb_source: Text,
    logo_source: Text,
    scrape_title_shot: bool,
    scrape_fanart: bool,
    scrape_box_back: bool,
}

/// # Safety
/// The list, settings and output pointers are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_result_media(
    medias: *const Media,
    count: usize,
    settings: &MediaSettings,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, url: Text),
) {
    // SAFETY: guaranteed by the caller
    let medias = if count == 0 {
        &[]
    } else {
        // SAFETY: the caller gives `count` entries
        unsafe { std::slice::from_raw_parts(medias, count) }
    };
    let mut pairs = Vec::with_capacity(medias.len());
    for media in medias {
        // SAFETY: guaranteed by the caller
        pairs.push(unsafe { (media.kind.get(), media.url.get()) });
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
        scrape_fanart: settings.scrape_fanart,
        scrape_box_back: settings.scrape_box_back,
    };
    for (id, url) in result_media(&pairs, &settings) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, id as u8, url[..].into()) }
    }
}
