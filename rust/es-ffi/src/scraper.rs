//! The page of the scraper.

use crate::settings_page::Label;
use crate::text::{sink, Append, Text};
use es_utils::metadata::Id;
use es_utils::scraper::{
    any_media, media_set_of, supported, supports, Filters, Game, Kind, List, ACCOUNTS,
};
use std::ffi::c_void;

/// Gives the choices of a list, or none if the site has nothing for it. `supported`: the medias of the site.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_choices(
    list: List,
    supported: u32,
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &Label, Text),
) {
    for (label, value) in list.choices(supported) {
        // SAFETY: guaranteed by the caller
        unsafe { add(context, &label.into(), value.as_bytes().into()) };
    }
}

/// The place that a filter starts with.
#[no_mangle]
pub extern "C" fn es_scraper_place(list: List, kept: i32) -> usize {
    list.place(kept)
}

#[repr(C)]
pub struct ScrapedGame {
    context: *mut c_void,
    scraped: unsafe extern "C" fn(*mut c_void) -> i64,
    misses_media: unsafe extern "C" fn(*mut c_void) -> bool,
    has_media: unsafe extern "C" fn(*mut c_void) -> bool,
}

impl Game for ScrapedGame {
    fn scraped(&self) -> i64 {
        // SAFETY: the caller of `es_scraper_takes` says that the function accepts the context
        unsafe { (self.scraped)(self.context) }
    }

    fn misses_media(&self) -> bool {
        // SAFETY: the caller of `es_scraper_takes` says that the function accepts the context
        unsafe { (self.misses_media)(self.context) }
    }

    fn has_media(&self) -> bool {
        // SAFETY: the caller of `es_scraper_takes` says that the function accepts the context
        unsafe { (self.has_media)(self.context) }
    }
}

/// Whether the filters keep a game. `games` and `age`: the places of their choices.
///
/// # Safety
/// The functions of the game accept its context.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_takes(
    games: usize,
    age: usize,
    now: i64,
    game: &ScrapedGame,
) -> bool {
    Filters { games, age }.takes(now, game)
}

#[no_mangle]
pub extern "C" fn es_scraper_replaces_medias(games: usize) -> bool {
    Filters { games, age: 0 }.replaces_medias()
}

/// Whether one of the medias that the site has and that the player wants is found.
///
/// # Safety
/// The functions accept `context`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_any_media(
    supported: u32,
    context: *mut c_void,
    is_wanted: unsafe extern "C" fn(*mut c_void, Text, bool) -> bool,
    is_found: unsafe extern "C" fn(*mut c_void, Id) -> bool,
) -> bool {
    any_media(
        supported,
        // SAFETY: guaranteed by the caller
        |setting, is_source| unsafe { is_wanted(context, setting.as_bytes().into(), is_source) },
        // SAFETY: the same
        |id| unsafe { is_found(context, id) },
    )
}

#[repr(C)]
pub struct AccountField {
    site: Text,
    label: Label,
    setting: Text,
    is_secret: bool,
}

/// Gives what to type for the accounts, site by site. A site does not work without its first field.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_accounts(
    context: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, &AccountField),
) {
    for (site, fields) in ACCOUNTS {
        for field in *fields {
            let field = AccountField {
                site: site.text.as_bytes().into(),
                label: field.label.into(),
                setting: field.setting.as_bytes().into(),
                is_secret: field.is_secret,
            };
            // SAFETY: guaranteed by the caller
            unsafe { add(context, &field) };
        }
    }
}

/// Gives the medias that a scraper supports, one by one.
///
/// # Safety
/// `add` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_supported_medias(
    kind: Kind,
    out: *mut c_void,
    add: unsafe extern "C" fn(*mut c_void, u8),
) {
    for media in supported(kind) {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, *media as u8) }
    }
}

/// The bit mask of the medias of a scraper.
#[no_mangle]
pub extern "C" fn es_scraper_media_set(kind: Kind) -> u32 {
    media_set_of(kind)
}

/// Whether a scraper supports a media.
#[no_mangle]
pub extern "C" fn es_scraper_supports_media(kind: Kind, media: u8) -> bool {
    let media = match media {
        1 => es_utils::scraper::Media::Screenshot,
        2 => es_utils::scraper::Media::Video,
        3 => es_utils::scraper::Media::Marquee,
        4 => es_utils::scraper::Media::Box2d,
        5 => es_utils::scraper::Media::Box3d,
        6 => es_utils::scraper::Media::FanArt,
        7 => es_utils::scraper::Media::TitleShot,
        8 => es_utils::scraper::Media::Cartridge,
        9 => es_utils::scraper::Media::Map,
        10 => es_utils::scraper::Media::Manual,
        11 => es_utils::scraper::Media::Wheel,
        12 => es_utils::scraper::Media::Mix,
        13 => es_utils::scraper::Media::BoxBack,
        14 => es_utils::scraper::Media::Magazine,
        15 => es_utils::scraper::Media::PadToKey,
        16 => es_utils::scraper::Media::Ratings,
        17 => es_utils::scraper::Media::Bezel,
        18 => es_utils::scraper::Media::ShortTitle,
        19 => es_utils::scraper::Media::Region,
        20 => es_utils::scraper::Media::WheelHd,
        _ => return false,
    };
    supports(kind, media)
}

/// Gives the name of the scraper to use: the requested one when not empty, else the configured one.
///
/// # Safety
/// The texts are valid, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_resolve_name(
    requested: Text,
    configured: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let (requested, configured) = unsafe { (requested.get(), configured.get()) };
    let name = es_utils::scraper::resolve_name(requested, configured);
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(name) };
}
