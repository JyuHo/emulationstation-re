//! What the scraper of `HfsDB` reads.

use crate::scraper_result::DateHost;
use crate::text::{sink, Append, Text, Texts};
use es_utils::hfs_db::{
    self, authorization, check, games_stopping, language, result_media, search_urls,
    stops_after_first, token, token_request, MediaSettings as ScraperMediaSettings, Problem,
};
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
    stops_after_first: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
) {
    // SAFETY: guaranteed by the caller
    let (json, language) = unsafe { (json.get(), language.get()) };
    for game in games_stopping(json, &String::from_utf8_lossy(language), stops_after_first) {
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

#[repr(C)]
pub struct MediaSettings {
    image_source: Text,
    thumb_source: Text,
    logo_source: Text,
    scrape_title_shot: bool,
    scrape_videos: bool,
    scrape_manual: bool,
    scrape_fanart: bool,
    scrape_box_back: bool,
}

/// # Safety
/// The texts and settings are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_result_media(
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
        scrape_manual: settings.scrape_manual,
        scrape_fanart: settings.scrape_fanart,
        scrape_box_back: settings.scrape_box_back,
    };
    for (id, url, format) in result_media(&urls, &settings) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, id as u8, url[..].into(), format[..].into()) }
    }
}

/// Gives the address, the body and the header of the request for a token. False when the login is not valid.
///
/// # Safety
/// The text is valid, and `give` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_token_request(
    login: Text,
    out: *mut c_void,
    give: unsafe extern "C" fn(out: *mut c_void, Text, Text, Text),
) -> bool {
    // SAFETY: guaranteed by the caller
    let request = token_request(unsafe { login.get() });
    match request {
        Some(request) => {
            // SAFETY: guaranteed by the caller; `give` copies the texts
            unsafe {
                give(
                    out,
                    request.url.as_bytes().into(),
                    request.body[..].into(),
                    request.authorization[..].into(),
                )
            };
            true
        }
        None => false,
    }
}

/// Gives the search addresses of a game.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_search_urls(
    name_override: Text,
    stem: Text,
    platforms: Texts,
    is_arcade: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, url: Text),
) {
    // SAFETY: guaranteed by the caller
    let (name_override, stem, platforms) =
        // SAFETY: guaranteed by the caller
        unsafe { (name_override.get(), stem.get(), platforms.get()) };
    for url in search_urls(name_override, stem, &platforms, is_arcade) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, url[..].into()) }
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_language(locale: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (locale, mut out) = unsafe { (locale.get(), sink(out, append)) };
    out(&language(locale));
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_stops_after_first(url: Text) -> bool {
    // SAFETY: guaranteed by the caller
    stops_after_first(unsafe { url.get() })
}

/// # Safety
/// The token is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_authorization(token: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe {
        sink(out, append)(&authorization(token.get()));
    }
}

/// The place of a media in the medias of a game, or -1 when the source is unknown.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_media_index(source: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    hfs_db::media_index(unsafe { source.get() }).map_or(-1, |index| index as i32)
}

/// Fills a result from its game. Gives false when an arcade game belongs to a home computer and is left out.
/// `id` is a MetaDataId.
///
/// # Safety
/// The game, settings, host and output callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_hfs_db_result(
    game: &Game,
    arcade_game: bool,
    settings: &MediaSettings,
    date_host: &DateHost,
    out: *mut c_void,
    add_field: unsafe extern "C" fn(*mut c_void, u8, Text),
    add_media: unsafe extern "C" fn(*mut c_void, u8, Text, Text),
) -> bool {
    // SAFETY: guaranteed by the caller
    let release_dates = game
        .release_dates
        .each_ref()
        // SAFETY: guaranteed by the caller
        .map(|text| unsafe { text.get().to_vec() });
    let medias = game
        .medias
        .each_ref()
        // SAFETY: guaranteed by the caller
        .map(|text| unsafe { text.get().to_vec() });
    let game = hfs_db::Game {
        system: (game.system >= 0).then_some(game.system),
        // SAFETY: guaranteed by the caller
        name: unsafe { game.name.get().to_vec() },
        // SAFETY: guaranteed by the caller
        description: unsafe { game.description.get().to_vec() },
        // SAFETY: guaranteed by the caller
        developer: unsafe { game.developer.get().to_vec() },
        // SAFETY: guaranteed by the caller
        publisher: unsafe { game.publisher.get().to_vec() },
        // SAFETY: guaranteed by the caller
        genre: unsafe { game.genre.get().to_vec() },
        // SAFETY: guaranteed by the caller
        players: unsafe { game.players.get().to_vec() },
        release_dates,
        medias,
    };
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
        scrape_manual: settings.scrape_manual,
        scrape_fanart: settings.scrape_fanart,
        scrape_box_back: settings.scrape_box_back,
    };
    let Some(result) = hfs_db::result(&game, arcade_game, &settings, date_host) else {
        return false;
    };
    for (id, value) in result.fields {
        // SAFETY: guaranteed by the caller; `add_field` copies the text
        unsafe { add_field(out, id as u8, value[..].into()) }
    }
    for (id, url, format) in result.medias {
        // SAFETY: guaranteed by the caller; `add_media` copies the texts
        unsafe { add_media(out, id as u8, url[..].into(), format[..].into()) }
    }
    true
}
