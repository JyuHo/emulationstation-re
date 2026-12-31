//! What the scraper of `TheGamesDB` reads.

use crate::scraper_result::DateHost;
use crate::text::{sink, Append, Text, Texts};
use es_utils::games_db::{
    self, check, dependencies, games, ids, images, images_url, refusal, resource_url,
    resource_wait_iterations, resources_dir, search_request, Kind,
    MediaSettings as ScraperMediaSettings, Names, Problem, RESOURCES, RESOURCE_POLL_MS,
};
use es_utils::genre::Genres;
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
        // SAFETY: guaranteed by the caller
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

/// Fills a result from its game. Gives false when it has no description and no media, and is left out.
/// `id` is a MetaDataId.
///
/// # Safety
/// The game, medias, settings, date host and callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_result(
    game: &Game,
    medias: *const Media,
    count: usize,
    settings: &MediaSettings,
    genres: Option<&Genres>,
    date_host: &DateHost,
    out: *mut c_void,
    add_field: unsafe extern "C" fn(*mut c_void, u8, Text),
    add_media: unsafe extern "C" fn(*mut c_void, u8, Text),
) -> bool {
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
    let game = games_db::Game {
        id: game.id,
        // SAFETY: guaranteed by the caller
        name: unsafe { game.name.get().to_vec() },
        // SAFETY: guaranteed by the caller
        description: unsafe { game.description.get().to_vec() },
        // SAFETY: guaranteed by the caller
        release_date: unsafe { game.release_date.get().to_vec() },
        // SAFETY: guaranteed by the caller
        developer: unsafe { game.developer.get().to_vec() },
        // SAFETY: guaranteed by the caller
        publisher: unsafe { game.publisher.get().to_vec() },
        // SAFETY: guaranteed by the caller
        genre: unsafe { game.genre.get().to_vec() },
        // SAFETY: guaranteed by the caller
        players: String::from_utf8_lossy(unsafe { game.players.get() }).into_owned(),
        // SAFETY: guaranteed by the caller
        cover: unsafe { game.cover.get().to_vec() },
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
        scrape_fanart: settings.scrape_fanart,
        scrape_box_back: settings.scrape_box_back,
    };
    let Some(result) = games_db::result(&game, &pairs, &settings, genres, date_host) else {
        return false;
    };
    for (id, value) in result.fields {
        // SAFETY: guaranteed by the caller; `add_field` copies the text
        unsafe { add_field(out, id as u8, value[..].into()) }
    }
    for (id, url) in result.medias {
        // SAFETY: guaranteed by the caller; `add_media` copies the text
        unsafe { add_media(out, id as u8, url[..].into()) }
    }
    true
}

#[repr(C)]
pub struct Resource {
    kind: u8,
    file: Text,
    endpoint: Text,
}

/// Gives the cache files of the names and their endpoints. False after the last one.
///
/// # Safety
/// `out` can be written.
#[no_mangle]
pub unsafe extern "C" fn es_games_db_resource(index: usize, out: *mut Resource) -> bool {
    let Some(resource) = RESOURCES.get(index) else {
        return false;
    };
    let resource = Resource {
        kind: resource.kind as u8,
        file: resource.file.as_bytes().into(),
        endpoint: resource.endpoint.as_bytes().into(),
    };
    // SAFETY: guaranteed by the caller
    unsafe { out.write(resource) };
    true
}

/// How many times the scraper waits for the cache files before giving up.
#[no_mangle]
pub extern "C" fn es_games_db_resource_wait_iterations() -> i32 {
    resource_wait_iterations()
}

/// The time between two looks at the requests of the cache files, in milliseconds.
#[no_mangle]
pub extern "C" fn es_games_db_resource_poll_ms() -> i32 {
    RESOURCE_POLL_MS
}
