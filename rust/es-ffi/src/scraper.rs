//! The page of the scraper.

use crate::settings_page::Label;
use crate::text::{append_to_vec, sink, Append, ByValue, Text};
use es_utils::metadata::Id;
use es_utils::scraper::{
    self, any_media, media_set_of, supported, supports, BoxChoice, CursorSystem, DialogPlacement,
    DialogRows, Filters, Game, Kind, List, ResultsStep, RunStep, StartKey, StartPlacement,
    StartStep, ACCOUNTS,
};
use std::ffi::c_void;

use es_utils::theme_page::Shown;

/// Gives the choices of a list, or none if the site has nothing for it. `supported`: the medias of the site.
///
/// # Safety
/// `add` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_choices(
    ByValue(list): ByValue<List>,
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
pub extern "C" fn es_scraper_place(ByValue(list): ByValue<List>, kept: i32) -> usize {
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
    ByValue(kind): ByValue<Kind>,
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
pub extern "C" fn es_scraper_media_set(ByValue(kind): ByValue<Kind>) -> u32 {
    media_set_of(kind)
}

/// Whether a scraper supports a media.
#[no_mangle]
pub extern "C" fn es_scraper_supports_media(ByValue(kind): ByValue<Kind>, media: u8) -> bool {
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

/// The title of a game in the single scrape dialog: its file name in capitals.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dialog_game_title(
    path: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let title = scraper::dialog_game_title(unsafe { path.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&title) }
}

/// The title of the system in the single scrape dialog.
///
/// # Safety
/// The text is valid and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_dialog_system_title(
    name: Text,
    out: *mut c_void,
    append: Append,
) {
    // SAFETY: guaranteed by the caller
    let title = scraper::dialog_system_title(unsafe { name.get() });
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&title) }
}

/// Where the single scrape dialog is on the screen.
#[no_mangle]
pub extern "C" fn es_scraper_dialog_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> DialogPlacement {
    scraper::dialog_placement(screen_width, screen_height, full_screen)
}

/// The rows of the single scrape dialog.
#[no_mangle]
pub extern "C" fn es_scraper_dialog_rows(
    size_height: f32,
    game_height: f32,
    system_height: f32,
    buttons_height: f32,
) -> DialogRows {
    scraper::dialog_rows(size_height, game_height, system_height, buttons_height)
}

/// Where the start page of the scraper is.
#[no_mangle]
pub extern "C" fn es_scraper_start_placement(
    screen_width: f32,
    screen_height: f32,
    menu_width: f32,
    menu_height: f32,
    size_width: f32,
    full_screen: bool,
) -> StartPlacement {
    scraper::start_placement(
        screen_width,
        screen_height,
        menu_width,
        menu_height,
        size_width,
        full_screen,
    )
}

/// What the start button does first.
#[no_mangle]
pub extern "C" fn es_scraper_start_step(has_system_without_platform: bool) -> StartStep {
    scraper::start_step(has_system_without_platform)
}

/// Whether a scrape already runs.
#[no_mangle]
pub extern "C" fn es_scraper_run_step(is_running: bool) -> RunStep {
    scraper::run_step(is_running)
}

/// What to do once the list of games to scrape is made.
#[no_mangle]
pub extern "C" fn es_scraper_results_step(is_empty: bool) -> ResultsStep {
    scraper::results_step(is_empty)
}

/// What a key does on the start page of the scraper.
#[no_mangle]
pub extern "C" fn es_scraper_start_key(is_back: bool, is_start: bool, is_down: bool) -> StartKey {
    scraper::start_key(is_back, is_start, is_down)
}

/// The warning when a selected system has no platform.
#[no_mangle]
pub extern "C" fn es_scraper_start_platform_warning() -> Label {
    Shown::from(scraper::start_platform_warning()).into()
}

/// The question when a scrape already runs.
#[no_mangle]
pub extern "C" fn es_scraper_start_running_question() -> Label {
    Shown::from(scraper::start_running_question()).into()
}

/// The message when no game fits the filters.
#[no_mangle]
pub extern "C" fn es_scraper_start_no_games() -> Label {
    Shown::from(scraper::start_no_games()).into()
}

/// What to do with a choice of the box media list when the image source changes.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_box_choice(value: Text, image: Text) -> BoxChoice {
    // SAFETY: guaranteed by the caller
    let (value, image) = unsafe { (value.get(), image.get()) };
    scraper::box_choice(value, image)
}

/// Whether the current scraper answers a need of the settings page.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_need_available(
    is_site: bool,
    is_media: bool,
    key: Text,
    feature: u32,
    scraper_name: Text,
    medias: u32,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (key, scraper_name) = unsafe { (key.get(), scraper_name.get()) };
    scraper::need_available(is_site, is_media, key, feature, scraper_name, medias)
}

/// Whether a system is offered on the scrape page. The platform is only asked when the system
/// can be scraped.
///
/// # Safety
/// `isSupported` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_system_scrapable(
    is_game_system: bool,
    is_collection: bool,
    has_platform_ignore: bool,
    context: *mut c_void,
    is_supported: unsafe extern "C" fn(*mut c_void) -> bool,
) -> bool {
    scraper::system_scrapable(
        is_game_system,
        is_collection,
        has_platform_ignore,
        // SAFETY: guaranteed by the caller
        || unsafe { is_supported(context) },
    )
}

/// What the view of the systems gives for the scrape page.
#[repr(C)]
pub struct SystemHostFunctions {
    context: *mut c_void,
    is_game_list: unsafe extern "C" fn(*mut c_void) -> bool,
    system_name: unsafe extern "C" fn(*mut c_void, *mut c_void, Append) -> bool,
    is_group_system: unsafe extern "C" fn(*mut c_void) -> bool,
    cursor_system: unsafe extern "C" fn(*mut c_void, *mut c_void, Append) -> u8,
}

struct SystemCallbacks<'a> {
    host: &'a SystemHostFunctions,
}

impl scraper::SystemHost for SystemCallbacks<'_> {
    fn is_game_list(&self) -> bool {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.is_game_list)(self.host.context) }
    }

    fn system_name(&self) -> Option<Vec<u8>> {
        let mut out = Vec::new();
        // SAFETY: `out` is a Vec for `append_to_vec`, and the function is valid for the call
        let has_name = unsafe {
            (self.host.system_name)(
                self.host.context,
                (&mut out as *mut Vec<u8>).cast::<c_void>(),
                append_to_vec,
            )
        };
        has_name.then_some(out)
    }

    fn is_group_system(&self) -> bool {
        // SAFETY: guaranteed by the caller
        unsafe { (self.host.is_group_system)(self.host.context) }
    }

    fn cursor_system(&self) -> CursorSystem {
        let mut out = Vec::new();
        // SAFETY: `out` is a Vec for `append_to_vec`, and the function is valid for the call
        let kind = unsafe {
            (self.host.cursor_system)(
                self.host.context,
                (&mut out as *mut Vec<u8>).cast::<c_void>(),
                append_to_vec,
            )
        };
        match kind {
            0 => CursorSystem::NoCursor,
            1 => CursorSystem::NoSystem,
            _ => CursorSystem::Named(out),
        }
    }
}

/// The system whose games the scrape page starts with. True when there is one, and its name is
/// given to `append`. The cursor is only looked for in a group system.
///
/// # Safety
/// The host callbacks accept `context`, and `append` accepts `out`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_current_system(
    host: &SystemHostFunctions,
    out: *mut c_void,
    append: Append,
) -> bool {
    let callbacks = SystemCallbacks { host };
    let Some(name) = scraper::current_system(&callbacks) else {
        return false;
    };
    // SAFETY: guaranteed by the caller
    unsafe { sink(out, append)(&name) };
    true
}

/// Whether a system is selected on the scrape page.
///
/// # Safety
/// The texts are valid.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_system_included(
    name: Text,
    has_platform: bool,
    current: Text,
) -> bool {
    // SAFETY: guaranteed by the caller
    let (name, current) = unsafe { (name.get(), current.get()) };
    scraper::system_included(name, has_platform, current)
}

/// The progress of the list of games to scrape.
#[no_mangle]
pub extern "C" fn es_scraper_search_progress(position: usize, count: usize) -> usize {
    scraper::search_progress(position, count)
}

type Say = unsafe extern "C" fn(context: *mut c_void, piece: Label);

/// The loading text while the searches are made.
///
/// # Safety
/// `say` accepts `context`.
#[no_mangle]
pub unsafe extern "C" fn es_scraper_search_wait_text(
    percent: usize,
    context: *mut c_void,
    say: Say,
) {
    let mut out = |piece: Shown| {
        // SAFETY: guaranteed by the caller
        unsafe { say(context, piece.into()) }
    };
    scraper::search_wait_text(percent, &mut out);
}
