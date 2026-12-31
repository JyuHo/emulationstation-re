//! What the scraper of `ScreenScraper` reads.

use crate::list::List;
use crate::text::{sink, Append, Text, Texts};
use es_utils::genre::Genres;
use es_utils::screen_scraper::{
    games, thread_count, wanted_medias, MediaSettings as ScraperMediaSettings, Problem, Search,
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
