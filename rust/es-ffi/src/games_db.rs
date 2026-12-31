//! What the scraper of `TheGamesDB` reads.

use crate::text::{sink, Append, Text, Texts};
use es_utils::games_db::{
    check, dependencies, games, ids, images, images_url, refusal, resource_url, resources_dir,
    result_fields, result_media, search_request, Kind, MediaSettings as ScraperMediaSettings,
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

/// The folder of the cache files, under the cache folder of ES.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_resources_dir(cache: Text, out: *mut c_void, append: Append) {
    // SAFETY: guaranteed by the caller
    let (cache, mut out) = unsafe { (cache.get(), sink(out, append)) };
    out(&resources_dir(cache));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_resource_url(
    endpoint: Text,
    api_key: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (endpoint, api_key, mut out) =
        unsafe { (endpoint.get(), api_key.get(), sink(out, append)) };
    out(&resource_url(endpoint, api_key));
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_images_url(
    api_key: Text,
    id: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (api_key, mut out) = unsafe { (api_key.get(), sink(out, append)) };
    out(&images_url(api_key, id));
}

/// Builds the search request and returns whether it is a game by its number. `cleanName` is only used
/// when `nameOverride` is empty.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_search_request(
    api_key: Text,
    name_override: Text,
    clean_name: Text,
    platforms: Texts,
    out: *mut c_void,
    append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (api_key, name_override, clean_name, platforms, mut out) = unsafe {
        (
            api_key.get(),
            name_override.get(),
            clean_name.get(),
            platforms.get(),
            sink(out, append),
        )
    };
    let request = search_request(api_key, name_override, clean_name, &platforms);
    out(&request.url);
    request.is_by_id
}

/// Gives the id and the address of the pictures of each game of an answer.
///
/// # Safety
/// The texts are valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_dependencies(
    json: Text,
    api_key: Text,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: Text, url: Text),
) {
    // SAFETY: guaranteed by the caller
    let (json, api_key) = unsafe { (json.get(), api_key.get()) };
    for (id, url) in dependencies(json, api_key) {
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, id[..].into(), url[..].into()) }
    }
}

/// `id` is a MetaDataId. The texts are only valid during the call.
///
/// # Safety
/// The game is valid, and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_result_fields(
    game: &Game,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, value: Text),
) {
    // SAFETY: guaranteed by the caller
    let (name, description, release_date, developer, publisher, genre, players) = unsafe {
        (
            game.name.get(),
            game.description.get(),
            game.release_date.get(),
            game.developer.get(),
            game.publisher.get(),
            game.genre.get(),
            game.players.get(),
        )
    };
    let game = es_utils::games_db::Game {
        id: game.id,
        name: name.to_vec(),
        description: description.to_vec(),
        release_date: release_date.to_vec(),
        developer: developer.to_vec(),
        publisher: publisher.to_vec(),
        genre: genre.to_vec(),
        players: String::from_utf8_lossy(players).into_owned(),
        cover: Vec::new(),
    };
    for (id, value) in result_fields(&game) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, id as u8, value[..].into()) }
    }
}
