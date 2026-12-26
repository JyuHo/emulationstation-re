//! The page of the scraper.

use crate::settings_page::Label;
use crate::text::Text;
use es_utils::metadata::Id;
use es_utils::scraper::{any_media, Filters, Game, List, ACCOUNTS};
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
