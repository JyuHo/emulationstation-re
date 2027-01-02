//! What the scrapers of Steam and of `SteamGridDB` read.

use crate::list::List;
use crate::text::{sink, Append, Text};
use es_utils::genre::Genres;
use es_utils::steam::{
    app_id, artwork_urls, is_launcher, is_same_title, items_request, items_url, language,
    launcher_app_id, query, result_fields, result_video, search, search_count, search_dependencies,
    search_url, supports_platform, uses_items_dependency, ResultGame, MAX_LAUNCHER_SIZE,
    REQUEST_OPTIONS,
};
use es_utils::steam_game::games;
use es_utils::steam_grid::{self, Kind};
use std::ffi::c_void;

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_app_id(stem: Text, content: Text) -> u32 {
    // SAFETY: guaranteed by the caller
    unsafe { app_id(stem.get(), content.get()) }
}

/// The text is always valid.
///
/// # Safety
/// The locale is valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_language(locale: Text) -> Text {
    // SAFETY: guaranteed by the caller
    language(unsafe { locale.get() }).as_bytes().into()
}

/// # Safety
/// The titles are valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_is_same_title(left: Text, right: Text) -> bool {
    // SAFETY: guaranteed by the caller
    unsafe { is_same_title(left.get(), right.get()) }
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_search(
    json: Text,
    title: Text,
    keeps_others: bool,
    count: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u32),
) {
    // SAFETY: guaranteed by the caller
    let ids = unsafe { search(json.get(), title.get(), keeps_others, count) };
    for id in ids {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, id) }
    }
}

/// Gives the ids of a search and the address that describes them. 0 when there is no search title,
/// 1 for a search without game, 2 with the address in `urlOut/urlAppend`.
///
/// # Safety
/// The texts are valid, and `add`/`append` accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_steam_search_dependencies(
    json: Text,
    title: Text,
    is_manual: bool,
    locale: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u32),
    url_out: *mut c_void,
    url_append: Append,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let (json, title, locale) = unsafe { (json.get(), title.get(), locale.get()) };
    if title.is_empty() {
        return 0;
    }
    let (ids, url) = search_dependencies(json, title, is_manual, locale);
    for id in ids {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, id) }
    }
    match url {
        Some(url) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(url_out, url_append)(&url) };
            2
        }
        None => 1,
    }
}

/// # Safety
/// The list and the text are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_items_request(
    ids: List<u32>,
    language: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let language = String::from_utf8_lossy(language.get());
        sink(out, append)(items_request(ids.get(), &language).as_bytes());
    }
}

/// A game of the store. The texts are only valid during the call that gives it.
#[repr(C)]
pub struct Game {
    app_id: u32,
    /// Negative when it is not known
    rating: f32,
    name: Text,
    description: Text,
    developer: Text,
    publisher: Text,
    genre: Text,
    release_date: Text,
    players: Text,
    screenshot: Text,
    cover: Text,
    logo: Text,
    fan_art: Text,
    video: Text,
}

/// # Safety
/// The text and the list are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_games(
    json: Text,
    ids: List<u32>,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
) {
    // SAFETY: guaranteed by the caller
    for game in unsafe { games(json.get(), ids.get()) } {
        let text = |text: &[u8]| text.into();
        let game = Game {
            app_id: game.app_id,
            rating: game.rating.unwrap_or(-1.0),
            name: text(&game.name),
            description: text(&game.description),
            developer: text(&game.developer),
            publisher: text(&game.publisher),
            genre: text(&game.genre),
            release_date: text(&game.release_date),
            players: text(&game.players),
            screenshot: text(&game.screenshot),
            cover: text(&game.cover),
            logo: text(&game.logo),
            fan_art: text(&game.fan_art),
            video: text(&game.video),
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &game) }
    }
}

fn kind(number: u8) -> Kind {
    match number {
        0 => Kind::Cover,
        1 => Kind::Logo,
        _ => Kind::FanArt,
    }
}

/// A part of the given text.
///
/// # Safety
/// The key is valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_grid_key(key: Text) -> Text {
    // SAFETY: guaranteed by the caller
    steam_grid::clean_key(unsafe { key.get() }).into()
}

/// `picture` is 0 for a cover, 1 for a logo, 2 for a fan art.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_grid_path(
    picture: u8,
    game: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        let game = String::from_utf8_lossy(game.get());
        sink(out, append)(steam_grid::images_path(kind(picture), &game).as_bytes());
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_grid_image(
    json: Text,
    picture: u8,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&steam_grid::image(json.get(), kind(picture))) }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_grid_name(json: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&steam_grid::game_name(json.get())) }
}

/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_grid_search(
    json: Text,
    title: Text,
    keeps_others: bool,
    count: usize,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: i32, name: Text),
) {
    // SAFETY: guaranteed by the caller
    let games = unsafe { steam_grid::search(json.get(), title.get(), keeps_others, count) };
    for (id, name) in games {
        // SAFETY: guaranteed by the caller; `add` copies the name
        unsafe { add(out, id, name[..].into()) }
    }
}

#[repr(C)]
pub struct Artwork {
    screenshot: Text,
    box_art: Text,
    logo: Text,
    fanart: Text,
}

#[repr(C)]
pub struct ArtworkSettings {
    image_source: Text,
    box_source: Text,
    logo_source: Text,
    scrape_fanart: bool,
}

/// # Safety
/// The structures are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_artwork(
    artwork: &Artwork,
    settings: &ArtworkSettings,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, url: Text, format: Text),
) {
    // SAFETY: guaranteed by the caller
    let (artwork, settings) = unsafe {
        (
            es_utils::steam::Artwork {
                screenshot: artwork.screenshot.get(),
                box_art: artwork.box_art.get(),
                logo: artwork.logo.get(),
                fanart: artwork.fanart.get(),
            },
            es_utils::steam::ArtworkSettings {
                image_source: settings.image_source.get(),
                box_source: settings.box_source.get(),
                logo_source: settings.logo_source.get(),
                scrape_fanart: settings.scrape_fanart,
            },
        )
    };
    for (id, url, format) in artwork_urls(&artwork, &settings) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, id as u8, url[..].into(), format[..].into()) }
    }
}

/// `id` is a MetaDataId.
///
/// # Safety
/// The game is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_result_fields(
    game: &Game,
    scrape_ratings: bool,
    genres: Option<&Genres>,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let (name, description, developer, publisher, genre, release_date, players) = unsafe {
        (
            game.name.get(),
            game.description.get(),
            game.developer.get(),
            game.publisher.get(),
            game.genre.get(),
            game.release_date.get(),
            game.players.get(),
        )
    };
    let game = ResultGame {
        name,
        description,
        developer,
        publisher,
        genre,
        release_date,
        players,
        rating: game.rating,
    };
    for (id, value) in result_fields(&game, scrape_ratings, genres) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, id as u8, value[..].into()) }
    }
}

/// `id` is a MetaDataId.
///
/// # Safety
/// The text is valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_result_video(
    video: Text,
    scrape_videos: bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, url: Text, format: Text),
) {
    // SAFETY: guaranteed by the caller
    let video = unsafe { video.get() };
    if let Some(url) = result_video(video, scrape_videos) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe {
            add(
                out,
                es_utils::metadata::Id::Video as u8,
                url.into(),
                b".mp4".as_slice().into(),
            )
        }
    }
}

/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_launcher_supported(extension: Text) -> bool {
    // SAFETY: guaranteed by the caller
    is_launcher(unsafe { extension.get() })
}

#[no_mangle]
pub extern "C" fn es_steam_launcher_max_size() -> u64 {
    MAX_LAUNCHER_SIZE
}

/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_launcher_app_id(
    extension: Text,
    stem: Text,
    content: Text,
) -> u32 {
    // SAFETY: guaranteed by the caller
    unsafe { launcher_app_id(extension.get(), stem.get(), content.get()) }
}

/// Gives the title to search and the app id, through `out_app_id` and `append`.
///
/// # Safety
/// The texts are valid, `out_app_id` is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_query(
    name_override: Text,
    stem: Text,
    game_name: Text,
    app_id: u32,
    out_app_id: *mut u32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let query = unsafe { query(name_override.get(), stem.get(), game_name.get(), app_id) };
    // SAFETY: guaranteed by the caller
    unsafe {
        *out_app_id = query.app_id;
        sink(out, append)(&query.title);
    }
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_search_url(title: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&search_url(title.get())) }
}

/// # Safety
/// The list and the locale are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_steam_items_url(
    ids: List<u32>,
    locale: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe {
        sink(out, append)(&items_url(ids.get(), locale.get()));
    }
}

#[no_mangle]
pub extern "C" fn es_steam_search_count(is_manual: bool) -> usize {
    search_count(is_manual)
}

#[repr(C)]
pub struct StoreRequestOptions {
    verify_ssl: bool,
    accept_compressed: bool,
}

#[no_mangle]
pub extern "C" fn es_steam_request_options() -> StoreRequestOptions {
    StoreRequestOptions {
        verify_ssl: REQUEST_OPTIONS.verify_ssl,
        accept_compressed: REQUEST_OPTIONS.accept_compressed,
    }
}

/// Whether the answer describes the games from a dependency: a search by name.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_steam_uses_items_dependency(title: Text) -> bool {
    // SAFETY: guaranteed by the caller
    uses_items_dependency(unsafe { title.get() })
}

/// Whether a system can be scraped by Steam: PC or Moonlight.
#[no_mangle]
pub extern "C" fn es_steam_supports_platform(has_pc: bool, has_moonlight: bool) -> bool {
    supports_platform(has_pc, has_moonlight)
}
