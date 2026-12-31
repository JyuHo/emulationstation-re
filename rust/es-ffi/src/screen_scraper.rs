//! What the scraper of `ScreenScraper` reads.

use crate::list::List;
use crate::scraper_result::DateHost;
use crate::text::{append_to_vec, sink, Append, Text, Texts};
use es_utils::genre::Genres;
use es_utils::metadata::{from_number, Id};
use es_utils::screen_scraper::{
    self, file_query, file_search_url, game_search_url, games, hash_query, hashes_file,
    override_search_url, platform_requests, platform_suffix, response_kind, result as build_result,
    romtaille_suffix, search_name, thread_count, thread_error, usable_threads, user_info_url,
    uses_stored_md5, wanted_medias, HashHost, MediaSettings as ScraperMediaSettings, Problem,
    ResponseKind, Search, WantedMedia,
};
use std::ffi::c_void;

#[repr(C)]
pub struct SearchData<'a> {
    file_languages: Text,
    file_region: Text,
    locale: Text,
    region: Text,
    sources: Texts,
    genres: Option<&'a Genres>,
    fast: bool,
}

#[repr(C)]
pub struct Media {
    source: usize,
    url: Text,
    extension: Text,
}

/// The texts are only valid during the call that gives the game.
#[repr(C)]
pub struct Game {
    id: Text,
    name: Text,
    description: Text,
    genre: Text,
    genre_ids: Text,
    family: Text,
    release_date: Text,
    developer: Text,
    publisher: Text,
    players: Text,
    keys: Text,
    medias: List<Media>,
    /// Negative when it is not known
    system: i32,
    note: i32,
    has_note: bool,
    for_adults: bool,
}

/// 0 for a right answer, 1 when it cannot be read (`append` receives why), 2 if the requests are too many.
///
/// # Safety
/// The texts are valid, `add` accepts `out`, and `append` accepts `error`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_games(
    xml: Text,
    search: &SearchData,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, game: &Game),
    error: *mut c_void,
    append: Append,
) -> u8 {
    // SAFETY: guaranteed by the caller
    let search = unsafe {
        Search {
            file_languages: search.file_languages.get(),
            file_region: search.file_region.get(),
            locale: search.locale.get(),
            region: search.region.get(),
            sources: search.sources.get(),
            is_fast: search.fast,
            genres: search.genres,
        }
    };
    // SAFETY: guaranteed by the caller
    let games = match games(unsafe { xml.get() }, &search) {
        Ok(games) => games,
        Err(Problem::Unreadable(message)) => {
            // SAFETY: guaranteed by the caller
            unsafe { sink(error, append)(message.as_bytes()) }
            return 1;
        }
        Err(Problem::TooManyRequests) => return 2,
    };
    for game in &games {
        let text = |text: &Vec<u8>| text[..].into();
        let medias = game.medias.iter().map(|media| Media {
            source: media.source,
            url: text(&media.url),
            extension: text(&media.extension),
        });
        let medias: Vec<_> = medias.collect();
        let game = Game {
            id: text(&game.id),
            name: text(&game.name),
            description: text(&game.description),
            genre: text(&game.genre),
            genre_ids: game.genre_ids.as_bytes().into(),
            family: text(&game.family),
            release_date: text(&game.release_date),
            developer: text(&game.developer),
            publisher: text(&game.publisher),
            players: text(&game.players),
            keys: text(&game.keys),
            medias: medias[..].into(),
            system: game.system.unwrap_or(-1),
            note: game.note.unwrap_or(0),
            has_note: game.note.is_some(),
            for_adults: game.is_for_adults,
        };
        // SAFETY: guaranteed by the caller; `add` copies the texts
        unsafe { add(out, &game) }
    }
    0
}

/// How many requests the player can make at the same time, or 0.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_threads(xml: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    thread_count(unsafe { xml.get() })
}

#[repr(C)]
pub struct MediaSettings {
    image_source: Text,
    thumb_source: Text,
    logo_source: Text,
    scrape_videos: bool,
    scrape_fanart: bool,
    scrape_box_back: bool,
    scrape_manual: bool,
    scrape_map: bool,
    scrape_title_shot: bool,
    scrape_bezel: bool,
}

/// The texts are only valid during the call. `id` is a MetaDataId.
///
/// # Safety
/// The settings are valid and `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_medias(
    settings: &MediaSettings,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, id: u8, source: Text),
) {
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
        scrape_videos: settings.scrape_videos,
        scrape_fanart: settings.scrape_fanart,
        scrape_box_back: settings.scrape_box_back,
        scrape_manual: settings.scrape_manual,
        scrape_map: settings.scrape_map,
        scrape_title_shot: settings.scrape_title_shot,
        scrape_bezel: settings.scrape_bezel,
    };
    for media in wanted_medias(&settings) {
        // SAFETY: guaranteed by the caller; `add` copies the text
        unsafe { add(out, media.id as u8, media.source.into()) }
    }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_rating(
    scrape_ratings: bool,
    has_note: bool,
    note: i32,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let mut out = unsafe { sink(out, append) };
    out(&es_utils::screen_scraper::rating(
        scrape_ratings,
        has_note,
        note,
    ));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_game_search_url(
    dev_login: Text,
    soft_name: Text,
    game_name: Text,
    is_search: bool,
    user: Text,
    password: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (dev_login, soft_name, game_name, user, password, mut out) = unsafe {
        (
            dev_login.get(),
            soft_name.get(),
            game_name.get(),
            user.get(),
            password.get(),
            sink(out, append),
        )
    };
    out(&game_search_url(
        dev_login, soft_name, game_name, is_search, user, password,
    ));
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_user_info_url(
    dev_login: Text,
    soft_name: Text,
    user: Text,
    password: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (dev_login, soft_name, user, password, mut out) = unsafe {
        (
            dev_login.get(),
            soft_name.get(),
            user.get(),
            password.get(),
            sink(out, append),
        )
    };
    out(&user_info_url(dev_login, soft_name, user, password));
}

/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_search_name(
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&search_name(name.get())) }
}

#[no_mangle]
pub extern "C" fn es_screen_scraper_uses_stored_md5(length: u64) -> bool {
    uses_stored_md5(length)
}

#[no_mangle]
pub extern "C" fn es_screen_scraper_hashes_file(length: u64) -> bool {
    hashes_file(length)
}

/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_hash_query(
    md5: Text,
    crc: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (md5, crc, mut out) = unsafe { (md5.get(), crc.get(), sink(out, append)) };
    out(&hash_query(md5, crc));
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_romtaille_suffix(
    length: u64,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&romtaille_suffix(length)) }
}

/// # Safety
/// `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_platform_suffix(
    id: u16,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&platform_suffix(id)) }
}

/// The search address of a file, with the name that is a folder or a file.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_file_url(
    dev_login: Text,
    soft_name: Text,
    display_name: Text,
    file_name: Text,
    is_directory: bool,
    user: Text,
    password: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (dev_login, soft_name, display_name, file_name, user, password) = unsafe {
        (
            dev_login.get(),
            soft_name.get(),
            display_name.get(),
            file_name.get(),
            user.get(),
            password.get(),
        )
    };
    let url = file_search_url(
        dev_login,
        soft_name,
        display_name,
        file_name,
        is_directory,
        user,
        password,
    );
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&url) };
}

/// The search address of a name that the player typed.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_override_search_url(
    dev_login: Text,
    soft_name: Text,
    name_override: Text,
    user: Text,
    password: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (dev_login, soft_name, name_override, user, password) = unsafe {
        (
            dev_login.get(),
            soft_name.get(),
            name_override.get(),
            user.get(),
            password.get(),
        )
    };
    let url = override_search_url(dev_login, soft_name, name_override, user, password);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&url) };
}

struct HashCallbacks {
    host: *mut c_void,
    file_size: unsafe extern "C" fn(*mut c_void, Text) -> u64,
    has_content_files: unsafe extern "C" fn(*mut c_void) -> bool,
    first_content_file: unsafe extern "C" fn(*mut c_void, *mut c_void, Append) -> bool,
    extract_archives: unsafe extern "C" fn(*mut c_void) -> bool,
    hash_file: unsafe extern "C" fn(*mut c_void, Text, bool, *mut c_void, Append),
}

impl HashHost for HashCallbacks {
    fn file_size(&mut self, path: &[u8]) -> u64 {
        // SAFETY: the callback only reads the text during the call
        unsafe { (self.file_size)(self.host, path.into()) }
    }

    fn has_content_files(&mut self) -> bool {
        // SAFETY: the callback accepts the host
        unsafe { (self.has_content_files)(self.host) }
    }

    fn extract_archives(&mut self) -> bool {
        // SAFETY: the callback accepts the host
        unsafe { (self.extract_archives)(self.host) }
    }

    fn first_content_file(&mut self) -> Option<Vec<u8>> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: the callback accepts the host and copies into `out`
        let found =
            // SAFETY: guaranteed by the caller
            unsafe { (self.first_content_file)(self.host, (&raw mut out).cast(), append_to_vec) };
        found.then_some(out)
    }

    fn hash_file(&mut self, path: &[u8], extract_archives: bool) -> Vec<u8> {
        let mut out: Vec<u8> = Vec::new();
        // SAFETY: the callback copies into `out`
        unsafe {
            (self.hash_file)(
                self.host,
                path.into(),
                extract_archives,
                (&raw mut out).cast(),
                append_to_vec,
            )
        };
        out
    }
}

/// Adds the hash and the size of a file to its search address. Gives the address in `queryOut/queryAppend`;
/// when it returns true, `md5Out/md5Append` received the computed MD5.
///
/// # Safety
/// The texts are valid, the host callbacks accept `host`, and the appends accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_file_query(
    base_path: Text,
    full_path: Text,
    md5: Text,
    crc: Text,
    host: *mut c_void,
    file_size: unsafe extern "C" fn(*mut c_void, Text) -> u64,
    has_content_files: unsafe extern "C" fn(*mut c_void) -> bool,
    first_content_file: unsafe extern "C" fn(*mut c_void, *mut c_void, Append) -> bool,
    extract_archives: unsafe extern "C" fn(*mut c_void) -> bool,
    hash_file: unsafe extern "C" fn(*mut c_void, Text, bool, *mut c_void, Append),
    query_out: *mut c_void,
    query_append: Append,
    md5_out: *mut c_void,
    md5_append: Append,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (base_path, full_path, md5, crc) =
        // SAFETY: guaranteed by the caller
        unsafe { (base_path.get(), full_path.get(), md5.get(), crc.get()) };
    let mut host = HashCallbacks {
        host,
        file_size,
        has_content_files,
        first_content_file,
        extract_archives,
        hash_file,
    };
    let (query, new_md5) = file_query(base_path, full_path, md5, crc, &mut host);
    // SAFETY: guaranteed by the caller
    unsafe {
        query_append(query_out, query.as_ptr(), query.len());
        let md5 = new_md5.as_deref().unwrap_or_default();
        md5_append(md5_out, md5.as_ptr(), md5.len());
    }
    new_md5.is_some()
}

/// Gives the search addresses of a game and the places of the platforms without a number.
///
/// # Safety
/// The texts are valid, and the callbacks accept their outputs.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_platform_requests(
    base_path: Text,
    numbers: Texts,
    url_out: *mut c_void,
    add_url: unsafe extern "C" fn(*mut c_void, Text),
    warn_out: *mut c_void,
    warn: unsafe extern "C" fn(*mut c_void, usize),
) {
    // SAFETY: guaranteed by the caller
    let (base_path, numbers) = unsafe { (base_path.get(), numbers.get()) };
    let plan = platform_requests(base_path, &numbers);
    for url in plan.urls {
        // SAFETY: guaranteed by the caller; `add_url` copies the text
        unsafe { add_url(url_out, url[..].into()) }
    }
    for index in plan.warnings {
        // SAFETY: guaranteed by the caller
        unsafe { warn(warn_out, index) }
    }
}

/// How many requests the player can make at the same time: at least one.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_usable_threads(xml: Text) -> i32 {
    // SAFETY: guaranteed by the caller
    usable_threads(unsafe { xml.get() })
}

/// The message of an error of an account request, with new lines instead of `<br>`.
///
/// # Safety
/// The text is valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_thread_error(
    message: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let message = unsafe { message.get() };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&thread_error(message)) }
}

#[repr(C)]
pub struct ResultSettings {
    scrape_ratings: bool,
    scrape_pad_to_key: bool,
}

/// Fills a result from its game. `id` is a MetaDataId.
///
/// # Safety
/// The game, settings, date host and output callbacks are valid.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_result(
    game: &Game,
    media_ids: *const u8,
    media_count: usize,
    settings: &ResultSettings,
    arcade_full_name: Text,
    genres: Option<&Genres>,
    date_host: &DateHost,
    out: *mut c_void,
    add_field: unsafe extern "C" fn(*mut c_void, u8, Text),
    add_media: unsafe extern "C" fn(*mut c_void, u8, Text, Text),
    set_p2k: unsafe extern "C" fn(*mut c_void, Text),
) {
    let media_ids = if media_count == 0 {
        &[]
    } else {
        // SAFETY: the caller gives `media_count` ids
        unsafe { std::slice::from_raw_parts(media_ids, media_count) }
    };
    let wanted: Vec<WantedMedia> = media_ids
        .iter()
        .map(|id| WantedMedia {
            id: from_number(usize::from(*id)).map_or(Id::Image, |field| field.id),
            source: b"",
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let medias = unsafe { game.medias.get() }
        .iter()
        .map(|media| screen_scraper::Media {
            source: media.source,
            // SAFETY: guaranteed by the caller
            url: unsafe { media.url.get().to_vec() },
            // SAFETY: guaranteed by the caller
            extension: unsafe { media.extension.get().to_vec() },
        })
        .collect();
    // SAFETY: guaranteed by the caller
    let game = screen_scraper::Game {
        // SAFETY: guaranteed by the caller
        id: unsafe { game.id.get().to_vec() },
        // SAFETY: guaranteed by the caller
        name: unsafe { game.name.get().to_vec() },
        // SAFETY: guaranteed by the caller
        description: unsafe { game.description.get().to_vec() },
        // SAFETY: guaranteed by the caller
        genre: unsafe { game.genre.get().to_vec() },
        // SAFETY: guaranteed by the caller
        genre_ids: String::from_utf8_lossy(unsafe { game.genre_ids.get() }).into_owned(),
        is_for_adults: game.for_adults,
        // SAFETY: guaranteed by the caller
        family: unsafe { game.family.get().to_vec() },
        // SAFETY: guaranteed by the caller
        release_date: unsafe { game.release_date.get().to_vec() },
        // SAFETY: guaranteed by the caller
        developer: unsafe { game.developer.get().to_vec() },
        // SAFETY: guaranteed by the caller
        publisher: unsafe { game.publisher.get().to_vec() },
        // SAFETY: guaranteed by the caller
        players: unsafe { game.players.get().to_vec() },
        system: (game.system >= 0).then_some(game.system),
        note: game.has_note.then_some(game.note),
        // SAFETY: guaranteed by the caller
        keys: unsafe { game.keys.get().to_vec() },
        medias,
    };
    // SAFETY: guaranteed by the caller
    let arcade_full_name = unsafe { arcade_full_name.get() };
    let result = build_result(
        &game,
        &wanted,
        settings.scrape_ratings,
        settings.scrape_pad_to_key,
        arcade_full_name,
        genres,
        date_host,
    );
    for (id, value) in result.fields {
        // SAFETY: guaranteed by the caller; `add_field` copies the text
        unsafe { add_field(out, id as u8, value[..].into()) }
    }
    for (id, url, format) in result.medias {
        // SAFETY: guaranteed by the caller; `add_media` copies the texts
        unsafe { add_media(out, id as u8, url[..].into(), format[..].into()) }
    }
    // SAFETY: guaranteed by the caller; `set_p2k` copies the text
    unsafe { set_p2k(out, result.p2k[..].into()) };
}

/// What an answer is: empty, an HTML error page, or XML.
///
/// # Safety
/// The text is valid.
#[no_mangle]
pub unsafe extern "C" fn es_screen_scraper_response_kind(response: Text) -> ResponseKind {
    // SAFETY: guaranteed by the caller
    response_kind(unsafe { response.get() })
}
