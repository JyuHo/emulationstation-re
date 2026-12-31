//! What the scraper of `ArcadeDB` reads.

use crate::scraper_result::DateHost;
use crate::text::{sink, Append, Text};
use es_utils::arcade_db::{
    self, check, games, result_media, search_url, supports_platform,
    MediaSettings as ScraperMediaSettings, Problem,
};
use es_utils::genre::Genres;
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
        // SAFETY: guaranteed by the caller
        unsafe { (name_override.get(), stem.get(), sink(out, append)) };
    out(&search_url(name_override, stem));
}

/// The place of a media in the medias of a game, or -1 when the source is unknown.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_media_index(source: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    arcade_db::media_index(unsafe { source.get() }).map_or(-1, |index| index as i32)
}

/// Fills a result from its game. `genres` can be null. `id` is a MetaDataId.
///
/// # Safety
/// The game, settings, date host and output callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_result(
    game: &Game,
    settings: &MediaSettings,
    genres: Option<&Genres>,
    date_host: &DateHost,
    out: *mut c_void,
    add_field: unsafe extern "C" fn(*mut c_void, u8, Text),
    add_media: unsafe extern "C" fn(*mut c_void, u8, Text, Text),
) {
    // SAFETY: guaranteed by the caller
    let medias = game
        .medias
        .each_ref()
        // SAFETY: guaranteed by the caller
        .map(|text| unsafe { text.get().to_vec() });
    let game = arcade_db::Game {
        // SAFETY: guaranteed by the caller
        name: unsafe { game.name.get().to_vec() },
        // SAFETY: guaranteed by the caller
        description: unsafe { game.description.get().to_vec() },
        // SAFETY: guaranteed by the caller
        year: unsafe { game.year.get().to_vec() },
        // SAFETY: guaranteed by the caller
        manufacturer: unsafe { game.manufacturer.get().to_vec() },
        // SAFETY: guaranteed by the caller
        genre: unsafe { game.genre.get().to_vec() },
        // SAFETY: guaranteed by the caller
        players: String::from_utf8_lossy(unsafe { game.players.get() }).into_owned(),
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
    };
    let result = arcade_db::result(&game, &settings, genres, date_host);
    for (id, value) in result.fields {
        // SAFETY: guaranteed by the caller; `add_field` copies the text
        unsafe { add_field(out, id as u8, value[..].into()) }
    }
    for (id, url, format) in result.medias {
        // SAFETY: guaranteed by the caller; `add_media` copies the texts
        unsafe { add_media(out, id as u8, url[..].into(), format[..].into()) }
    }
}

/// Whether a system can be scraped: arcade, Neo Geo and LCD games, but not TeknoParrot.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_arcade_db_supports_platform(
    has_system: bool,
    system_name: Text,
    has_arcade: bool,
    has_neogeo: bool,
    has_lcd_games: bool,
) -> bool {
    // SAFETY: guaranteed by the caller
    let system_name = unsafe { system_name.get() };
    supports_platform(
        has_system,
        system_name,
        has_arcade,
        has_neogeo,
        has_lcd_games,
    )
}
