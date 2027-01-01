//! The page of the scraper: the medias it can ask for, the games that it takes, and the accounts of the sites.

use crate::case;
use crate::metadata::Id;
use crate::path::file_name;
use crate::settings_page::{raw, tr, Label};
use crate::theme_page::Shown;
use crate::ui_texts::{self, Plural, Texts, Value};

/// A scraper, in the order of `Scraper::getScraperKind`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    ScreenScraper,
    GamesDb,
    HfsDb,
    Igdb,
    ArcadeDb,
    Steam,
    SteamGridDb,
}

/// The medias that a scraper supports, in the order of `std::set<ScraperMediaSource>`.
pub fn supported(kind: Kind) -> &'static [Media] {
    use Media::*;
    match kind {
        Kind::ScreenScraper => &[
            Screenshot, Video, Marquee, Box2d, Box3d, FanArt, TitleShot, Map, Manual, Wheel, Mix,
            BoxBack, PadToKey, Ratings, Bezel, Region, WheelHd,
        ],
        Kind::GamesDb => &[Screenshot, Box2d, FanArt, TitleShot, Wheel],
        Kind::HfsDb => &[
            Screenshot, Video, Marquee, Box2d, Box3d, FanArt, TitleShot, Manual, Wheel, BoxBack,
        ],
        Kind::Igdb => &[Screenshot, Box2d, FanArt],
        Kind::ArcadeDb => &[Screenshot, Video, Marquee, Box2d, TitleShot, ShortTitle],
        Kind::Steam => &[Screenshot, Video, Box2d, FanArt, Wheel, Ratings],
        Kind::SteamGridDb => &[Box2d, FanArt, Wheel],
    }
}

/// Whether a scraper supports this media.
pub fn supports(kind: Kind, media: Media) -> bool {
    supported(kind).contains(&media)
}

/// The bit mask of the medias of a scraper: one bit for each `Media`.
pub fn media_set_of(kind: Kind) -> u32 {
    set(supported(kind))
}

/// What a site has, as a set: the places are the numbers of `Scraper::ScraperMediaSource`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Media {
    Screenshot = 1,
    Video,
    Marquee,
    Box2d,
    Box3d,
    FanArt,
    TitleShot,
    Cartridge,
    Map,
    Manual,
    Wheel,
    Mix,
    BoxBack,
    Magazine,
    PadToKey,
    Ratings,
    Bezel,
    ShortTitle,
    Region,
    WheelHd,
}

const fn set(medias: &[Media]) -> u32 {
    let mut result = 0;
    let mut at = 0;
    while at < medias.len() {
        result |= 1 << medias[at] as u32;
        at += 1;
    }
    result
}

/// The lists of the page.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum List {
    /// What goes in `<image>`, `<thumbnail>` and `<marquee>`.
    Image,
    Box,
    Logo,
    /// The filters: the value that is kept is the place of the choice.
    Games,
    Ages,
}

struct Source {
    label: Label,
    value: &'static str,
    /// Always there without it.
    media: Option<Media>,
}

const fn source(label: Label, value: &'static str, media: Media) -> Source {
    Source {
        label,
        value,
        media: Some(media),
    }
}

const fn always(label: Label) -> Source {
    Source {
        label,
        value: "",
        media: None,
    }
}

const IMAGES: &[Source] = &[
    source(tr("SCREENSHOT"), "ss", Media::Screenshot),
    source(tr("TITLE SCREENSHOT"), "sstitle", Media::TitleShot),
    source(tr("MIX V1"), "mixrbv1", Media::Mix),
    source(tr("MIX V2"), "mixrbv2", Media::Mix),
    source(tr("BOX 2D"), "box-2D", Media::Box2d),
    source(tr("BOX 3D"), "box-3D", Media::Box3d),
    source(tr("FAN ART"), "fanart", Media::FanArt),
    always(tr("NONE")),
];

const BOXES: &[Source] = &[
    always(tr("NONE")),
    source(tr("BOX 2D"), "box-2D", Media::Box2d),
    source(tr("BOX 3D"), "box-3D", Media::Box3d),
];

const LOGOS: &[Source] = &[
    always(tr("NONE")),
    source(tr("HD WHEEL"), "wheel-hd", Media::Wheel),
    source(tr("WHEEL"), "wheel", Media::Wheel),
    source(tr("MARQUEE"), "marquee", Media::Marquee),
];

const GAMES: &[Source] = &[
    always(tr("ALL")),
    always(tr("GAMES MISSING ANY MEDIA")),
    always(tr("GAMES MISSING ALL MEDIA")),
];

const AGES: &[Source] = &[
    always(tr("NO")),
    always(tr("LAST DAY")),
    always(tr("LAST WEEK")),
    always(tr("LAST 15 DAYS")),
    always(tr("LAST MONTH")),
    always(tr("LAST 3 MONTHS")),
    always(tr("LAST YEAR")),
];

/// The days of `AGES`.
const DAYS: [i64; 7] = [0, 1, 7, 15, 31, 90, 365];
const DAY: i64 = 24 * 60 * 60;

const ANY_MISSING: usize = 1;
const ALL_MISSING: usize = 2;

impl List {
    const fn sources(self) -> &'static [Source] {
        match self {
            Self::Image => IMAGES,
            Self::Box => BOXES,
            Self::Logo => LOGOS,
            Self::Games => GAMES,
            Self::Ages => AGES,
        }
    }

    /// The text and the value of the choices. None of them for a list that the site cannot fill.
    pub fn choices(self, supported: u32) -> impl Iterator<Item = (Label, &'static str)> {
        let has = move |media: Media| supported & set(&[media]) != 0;
        let sources = self.sources();
        let is_filter = matches!(self, Self::Games | Self::Ages);
        let is_shown = is_filter || sources.iter().any(|s| s.media.is_some_and(has));
        sources
            .iter()
            .filter(move |s| is_shown && s.media.is_none_or(has))
            .map(|s| (s.label, s.value))
    }

    /// The place that a filter starts with: `kept` is the one of the settings.
    pub fn place(self, kept: i32) -> usize {
        let other = if self == Self::Ages { 3 } else { ANY_MISSING };
        usize::try_from(kept)
            .ok()
            .filter(|place| *place < self.sources().len())
            .unwrap_or(other)
    }
}

/// What the filters ask about a game. The answers that need the disk are only asked for when they matter.
pub trait Game {
    /// When the site gave it, or 0.
    fn scraped(&self) -> i64;
    fn misses_media(&self) -> bool;
    fn has_media(&self) -> bool;
}

/// The places of the choices.
#[derive(Clone, Copy, Debug)]
pub struct Filters {
    pub games: usize,
    pub age: usize,
}

impl Filters {
    pub fn takes(self, now: i64, game: &impl Game) -> bool {
        let days = DAYS.get(self.age).copied().unwrap_or_default();
        if days > 0 && game.scraped() > now - days * DAY {
            return false;
        }
        match self.games {
            ANY_MISSING => game.misses_media(),
            ALL_MISSING => !game.has_media(),
            _ => true,
        }
    }

    /// The medias that are there are kept when the others are looked for.
    pub const fn replaces_medias(self) -> bool {
        self.games != ANY_MISSING
    }
}

/// A media of a game that the filters look at.
struct Looked {
    /// One of them is enough.
    media: u32,
    /// Whether the player wants it.
    setting: &'static str,
    /// The setting is the source of the media: it is wanted if there is one. Or else it is a switch.
    is_source: bool,
    field: Id,
}

const fn looked(media: Media, setting: &'static str, field: Id) -> Looked {
    Looked {
        media: set(&[media]),
        setting,
        is_source: false,
        field,
    }
}

const fn from_source(medias: &[Media], setting: &'static str, field: Id) -> Looked {
    Looked {
        media: set(medias),
        setting,
        is_source: true,
        field,
    }
}

const LOOKED: &[Looked] = &[
    from_source(
        &[
            Media::Screenshot,
            Media::Box2d,
            Media::Box3d,
            Media::Mix,
            Media::TitleShot,
            Media::FanArt,
        ],
        "ScrapperImageSrc",
        Id::Image,
    ),
    from_source(
        &[Media::Box2d, Media::Box3d],
        "ScrapperThumbSrc",
        Id::Thumbnail,
    ),
    from_source(
        &[Media::Wheel, Media::Marquee],
        "ScrapperLogoSrc",
        Id::Marquee,
    ),
    looked(Media::Manual, "ScrapeManual", Id::Manual),
    looked(Media::Map, "ScrapeMap", Id::Map),
    looked(Media::FanArt, "ScrapeFanart", Id::FanArt),
    looked(Media::Video, "ScrapeVideos", Id::Video),
    looked(Media::BoxBack, "ScrapeBoxBack", Id::BoxBack),
    looked(Media::TitleShot, "ScrapeTitleShot", Id::TitleShot),
    looked(Media::Cartridge, "ScrapeCartridge", Id::Cartridge),
    looked(Media::Bezel, "ScrapeBezel", Id::Bezel),
];

/// Whether one of the medias that the site has and that the player wants is there, or is missing.
/// `is_wanted`: from the name of the setting, and whether it is a source.
pub fn any_media(
    supported: u32,
    is_wanted: impl Fn(&'static str, bool) -> bool,
    is_found: impl Fn(Id) -> bool,
) -> bool {
    LOOKED.iter().any(|media| {
        supported & media.media != 0
            && is_wanted(media.setting, media.is_source)
            && is_found(media.field)
    })
}

/// The scraper to use: the requested one when it is not empty, else the configured one.
pub fn resolve_name<'a>(requested: &'a [u8], configured: &'a [u8]) -> &'a [u8] {
    if requested.is_empty() {
        configured
    } else {
        requested
    }
}

/// Something to type for an account. The site does not work without the first one.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Field {
    pub label: Label,
    pub setting: &'static str,
    pub is_secret: bool,
}

const fn open(label: Label, setting: &'static str) -> Field {
    Field {
        label,
        setting,
        is_secret: false,
    }
}

const fn secret(label: Label, setting: &'static str) -> Field {
    Field {
        label,
        setting,
        is_secret: true,
    }
}

pub const ACCOUNTS: &[(Label, &[Field])] = &[
    (
        raw("SCREENSCRAPER"),
        &[
            open(tr("USERNAME"), "ScreenScraperUser"),
            secret(tr("PASSWORD"), "ScreenScraperPass"),
            open(tr("DEVELOPER ID"), "ScreenScraperDevID"),
            secret(tr("DEVELOPER PASSWORD"), "ScreenScraperDevPassword"),
        ],
    ),
    (
        raw("HFSDB"),
        &[
            open(tr("USERNAME"), "HfsDBUser"),
            secret(tr("PASSWORD"), "HfsDBPassword"),
        ],
    ),
    (raw("THEGAMESDB"), &[secret(tr("API KEY"), "GamesDBAPIKey")]),
    (
        raw("IGDB"),
        &[
            open(tr("CLIENT ID"), "IGDBClientID"),
            secret(tr("CLIENT SECRET"), "IGDBSecret"),
        ],
    ),
    (
        raw("STEAMGRIDDB"),
        &[secret(tr("API KEY"), "SteamGridDBAPIKey")],
    ),
];

/// What the page of the accounts says: how many sites have their first field filled.
pub fn accounts_state(configured: &[u8], texts: &mut impl Texts) -> Vec<u8> {
    let count = configured.iter().filter(|value| **value != 0).count() as i32;
    if count == 0 {
        return texts.label(tr("NOT CONFIGURED"));
    }
    let template = texts.plural(Plural::Accounts, count);
    ui_texts::format_template(
        &template,
        &[Value::Int(count), Value::Int(configured.len() as i32)],
    )
}

/// The title of a game in the dialog of a single scrape: its file name in capitals.
pub fn dialog_game_title(path: &[u8]) -> Vec<u8> {
    case::upper(file_name(path))
}

/// The name of the system in the dialog of a single scrape.
pub fn dialog_system_title(name: &[u8]) -> Vec<u8> {
    case::upper(name)
}

/// Where the dialog of a single scrape is on the screen.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct DialogPlacement {
    pub width: f32,
    pub height: f32,
    pub x: f32,
    pub y: f32,
}

pub fn dialog_placement(
    screen_width: f32,
    screen_height: f32,
    full_screen: bool,
) -> DialogPlacement {
    let (width, height) = if full_screen {
        (screen_width, screen_height)
    } else {
        (screen_width * 0.90, screen_height * 0.85)
    };
    DialogPlacement {
        width,
        height,
        x: (screen_width - width) / 2.0,
        y: (screen_height - height) / 2.0,
    }
}

/// The rows of the dialog of a single scrape. Row 5 is the search panel and keeps its own height.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct DialogRows {
    pub row0: f32,
    pub row1: f32,
    pub row2: f32,
    pub row3: f32,
    pub row4: f32,
    pub row6: f32,
}

pub fn dialog_rows(
    size_height: f32,
    game_height: f32,
    system_height: f32,
    buttons_height: f32,
) -> DialogRows {
    DialogRows {
        row0: 0.04,
        row1: game_height / size_height,
        row2: 0.04,
        row3: system_height / size_height,
        row4: 0.04,
        row6: buttons_height / size_height,
    }
}

/// Where the start page of the scraper is.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
#[repr(C)]
pub struct StartPlacement {
    pub x: f32,
    pub y: f32,
}

pub fn start_placement(
    screen_width: f32,
    screen_height: f32,
    menu_width: f32,
    menu_height: f32,
    size_width: f32,
    full_screen: bool,
) -> StartPlacement {
    if full_screen {
        StartPlacement {
            x: (screen_width - menu_width) / 2.0,
            y: (screen_height - menu_height) / 2.0,
        }
    } else {
        StartPlacement {
            x: (size_width - menu_width) / 2.0,
            y: screen_height * 0.15,
        }
    }
}

/// What the start button of the scraper does first.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StartStep {
    WarnPlatforms,
    Scrape,
}

pub fn start_step(has_system_without_platform: bool) -> StartStep {
    if has_system_without_platform {
        StartStep::WarnPlatforms
    } else {
        StartStep::Scrape
    }
}

/// Whether a scrape already runs.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum RunStep {
    AskStop,
    Start,
}

pub fn run_step(is_running: bool) -> RunStep {
    if is_running {
        RunStep::AskStop
    } else {
        RunStep::Start
    }
}

/// What to do once the list of games to scrape is made.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum ResultsStep {
    NoGames,
    Start,
}

pub fn results_step(is_empty: bool) -> ResultsStep {
    if is_empty {
        ResultsStep::NoGames
    } else {
        ResultsStep::Start
    }
}

/// What a key does on the start page of the scraper.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum StartKey {
    None,
    Close,
    CloseAll,
}

pub fn start_key(is_back: bool, is_start: bool, is_down: bool) -> StartKey {
    if !is_down {
        StartKey::None
    } else if is_back {
        StartKey::Close
    } else if is_start {
        StartKey::CloseAll
    } else {
        StartKey::None
    }
}

pub fn start_platform_warning() -> Label {
    tr("WARNING: SOME OF YOUR SELECTED SYSTEMS DO NOT HAVE A PLATFORM SET. RESULTS MAY BE FOR DIFFERENT SYSTEMS!\nCONTINUE ANYWAY?")
}

pub fn start_running_question() -> Label {
    tr("SCRAPING IS RUNNING. DO YOU WANT TO STOP IT?")
}

pub fn start_no_games() -> Label {
    tr("NO GAMES FIT THAT CRITERIA.")
}

/// Whether a system is selected on the scrape page when nothing was chosen before.
pub fn system_included(name: &[u8], has_platform: bool, current: &[u8]) -> bool {
    has_platform && (current.is_empty() || name == current)
}

/// What to do with a choice of the box media list when the image source changes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum BoxChoice {
    /// The choice has no value, such as "NONE".
    Ignore,
    /// It is already the image source, so it is taken out of the list.
    Remove,
    /// It can be offered for the box.
    Add,
}

pub fn box_choice(value: &[u8], image: &[u8]) -> BoxChoice {
    if value.is_empty() {
        BoxChoice::Ignore
    } else if value == image {
        BoxChoice::Remove
    } else {
        BoxChoice::Add
    }
}

/// Whether the bit of a media is in the set of a scraper. A bit above 31 was undefined in C++ and
/// is not set here.
pub fn media_enabled(medias: u32, feature: u32) -> bool {
    feature < 32 && medias & (1u32 << feature) != 0
}

/// Whether the current scraper answers a need of the settings page: it is the site, or it has the
/// media.
pub fn need_available(
    is_site: bool,
    is_media: bool,
    key: &[u8],
    feature: u32,
    scraper_name: &[u8],
    medias: u32,
) -> bool {
    if is_site {
        scraper_name == key
    } else {
        is_media && media_enabled(medias, feature)
    }
}

/// Whether a system is offered on the scrape page. The platform is only asked once the system is
/// one that can be scraped.
pub fn system_scrapable(
    is_game_system: bool,
    is_collection: bool,
    has_platform_ignore: bool,
    is_supported: impl FnOnce() -> bool,
) -> bool {
    is_game_system && !is_collection && !has_platform_ignore && is_supported()
}

/// What the cursor of a group system gives for the scrape page.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum CursorSystem {
    /// No game list or no game under the cursor: the group itself stays the current system.
    NoCursor,
    /// The game under the cursor has no system.
    NoSystem,
    /// The system of the game under the cursor.
    Named(Vec<u8>),
}

/// What the scrape page asks of the view of the systems. The calls are only made when they matter.
pub trait SystemHost {
    fn is_game_list(&self) -> bool;
    /// The name of the system shown, or None when there is no system.
    fn system_name(&self) -> Option<Vec<u8>>;
    fn is_group_system(&self) -> bool;
    /// Only asked for a group system.
    fn cursor_system(&self) -> CursorSystem;
}

/// The system whose games the scrape page starts with, when there is one.
pub fn current_system(host: &impl SystemHost) -> Option<Vec<u8>> {
    if !host.is_game_list() {
        return None;
    }
    let system = host.system_name()?;
    if !host.is_group_system() {
        return Some(system);
    }
    match host.cursor_system() {
        CursorSystem::NoCursor => Some(system),
        CursorSystem::NoSystem => None,
        CursorSystem::Named(name) => Some(name),
    }
}

/// The progress of the list of the games to scrape, `position` starting at 1.
pub fn search_progress(position: usize, count: usize) -> usize {
    if count == 0 {
        0
    } else {
        position * 100 / count
    }
}

/// The text of the loading screen while the searches are made.
pub fn search_wait_text(percent: usize, out: &mut dyn FnMut(Shown)) {
    let label: Label = tr("PLEASE WAIT");
    out(label.into());
    let percent = format!(" {percent}%");
    out(Shown {
        text: percent.as_bytes(),
        is_translated: false,
    });
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::Cell;

    fn values(list: List, medias: &[Media]) -> Vec<&'static str> {
        list.choices(set(medias)).map(|(_, value)| value).collect()
    }

    #[test]
    fn a_source_that_the_site_does_not_have_is_left_out() {
        let steam = [Media::Screenshot, Media::Box2d, Media::Wheel, Media::FanArt];
        assert_eq!(values(List::Image, &steam), ["ss", "box-2D", "fanart", ""]);
        assert_eq!(values(List::Box, &steam), ["", "box-2D"]);
        assert_eq!(values(List::Logo, &steam), ["", "wheel-hd", "wheel"]);
        assert!(values(List::Box, &[Media::Screenshot]).is_empty());
        assert!(values(List::Image, &[Media::Video]).is_empty());
    }

    #[test]
    fn the_filters_do_not_depend_on_the_site() {
        assert_eq!(List::Games.choices(0).count(), 3);
        assert_eq!(List::Ages.choices(0).count(), DAYS.len());
    }

    #[test]
    fn a_place_out_of_the_list_is_the_usual_one() {
        assert_eq!([-1, 0, 2, 3].map(|at| List::Games.place(at)), [1, 0, 2, 1]);
        assert_eq!([-1, 0, 6, 7].map(|at| List::Ages.place(at)), [3, 0, 6, 3]);
    }

    struct Seen {
        scraped: i64,
        misses: bool,
        has: bool,
        /// How many times the disk was read.
        asked: Cell<usize>,
    }

    impl Game for Seen {
        fn scraped(&self) -> i64 {
            self.scraped
        }
        fn misses_media(&self) -> bool {
            self.asked.set(self.asked.get() + 1);
            self.misses
        }
        fn has_media(&self) -> bool {
            self.asked.set(self.asked.get() + 1);
            self.has
        }
    }

    fn game(scraped: i64, misses: bool, has: bool) -> Seen {
        Seen {
            scraped,
            misses,
            has,
            asked: Cell::new(0),
        }
    }

    #[test]
    fn a_game_scraped_a_short_time_ago_is_left_out() {
        let now = 1_000 * DAY;
        let takes = |age, scraped| Filters { games: 0, age }.takes(now, &game(scraped, true, true));
        assert!(takes(0, now));
        assert!(takes(3, 0));
        for (age, days) in DAYS.iter().enumerate().skip(1) {
            assert!(takes(age, now - days * DAY));
            assert!(!takes(age, now - days * DAY + 1));
        }
        let recent = game(now, true, true);
        assert!(!Filters { games: 1, age: 1 }.takes(now, &recent));
        assert_eq!(recent.asked.get(), 0);
    }

    #[test]
    fn the_medias_that_are_there_are_kept_if_another_one_is_missing() {
        let takes = |games, misses, has| Filters { games, age: 0 }.takes(0, &game(0, misses, has));
        assert!(takes(0, false, true));
        assert!(takes(1, true, true) && !takes(1, false, true));
        assert!(takes(2, true, false) && !takes(2, true, true));
        let replaces = [0, 1, 2].map(|games| Filters { games, age: 0 }.replaces_medias());
        assert_eq!(replaces, [true, false, true]);
    }

    #[test]
    fn a_media_counts_if_the_site_has_it_and_the_player_wants_it() {
        let all = set(&[Media::Video, Media::Wheel]);
        let is_there = |id| id == Id::Video;
        assert!(any_media(all, |_, _| true, is_there));
        assert!(!any_media(set(&[Media::Wheel]), |_, _| true, is_there));
        assert!(!any_media(all, |name, _| name != "ScrapeVideos", is_there));
        assert!(any_media(
            all,
            |_, is_source| is_source,
            |id| id == Id::Marquee
        ));
    }

    #[test]
    fn supported_medias_of_each_scraper() {
        assert_eq!(
            supported(Kind::ScreenScraper),
            [
                Media::Screenshot,
                Media::Video,
                Media::Marquee,
                Media::Box2d,
                Media::Box3d,
                Media::FanArt,
                Media::TitleShot,
                Media::Map,
                Media::Manual,
                Media::Wheel,
                Media::Mix,
                Media::BoxBack,
                Media::PadToKey,
                Media::Ratings,
                Media::Bezel,
                Media::Region,
                Media::WheelHd,
            ]
        );
        assert_eq!(
            supported(Kind::GamesDb),
            [
                Media::Screenshot,
                Media::Box2d,
                Media::FanArt,
                Media::TitleShot,
                Media::Wheel
            ]
        );
        assert_eq!(
            supported(Kind::HfsDb),
            [
                Media::Screenshot,
                Media::Video,
                Media::Marquee,
                Media::Box2d,
                Media::Box3d,
                Media::FanArt,
                Media::TitleShot,
                Media::Manual,
                Media::Wheel,
                Media::BoxBack,
            ]
        );
        assert_eq!(
            supported(Kind::Igdb),
            [Media::Screenshot, Media::Box2d, Media::FanArt]
        );
        assert_eq!(
            supported(Kind::ArcadeDb),
            [
                Media::Screenshot,
                Media::Video,
                Media::Marquee,
                Media::Box2d,
                Media::TitleShot,
                Media::ShortTitle,
            ]
        );
        assert_eq!(
            supported(Kind::Steam),
            [
                Media::Screenshot,
                Media::Video,
                Media::Box2d,
                Media::FanArt,
                Media::Wheel,
                Media::Ratings,
            ]
        );
        assert_eq!(
            supported(Kind::SteamGridDb),
            [Media::Box2d, Media::FanArt, Media::Wheel]
        );
        assert!(supports(Kind::Steam, Media::Screenshot));
        assert!(!supports(Kind::Steam, Media::Manual));
        assert_eq!(media_set_of(Kind::Igdb), (1 << 1) | (1 << 4) | (1 << 6));
        let full = [
            Media::Screenshot,
            Media::Video,
            Media::Marquee,
            Media::Box2d,
            Media::Box3d,
            Media::FanArt,
            Media::TitleShot,
            Media::Map,
            Media::Manual,
            Media::Wheel,
            Media::Mix,
            Media::BoxBack,
            Media::PadToKey,
            Media::Ratings,
            Media::Bezel,
            Media::Region,
            Media::WheelHd,
        ];
        let expected = full
            .iter()
            .fold(0, |mask, media| mask | (1 << *media as u32));
        assert_eq!(media_set_of(Kind::ScreenScraper), expected);
    }

    #[test]
    fn the_configured_scraper_is_the_fallback() {
        assert_eq!(resolve_name(b"Steam", b"IGDB"), b"Steam");
        assert_eq!(resolve_name(b"", b"IGDB"), b"IGDB");
        assert_eq!(resolve_name(b"", b""), b"");
    }
    fn text(out: impl FnOnce(&mut dyn FnMut(Shown))) -> String {
        let mut bytes = Vec::new();
        let mut append = |piece: Shown| {
            if piece.is_translated {
                bytes.extend_from_slice(b"_");
            }
            bytes.extend_from_slice(piece.text);
        };
        out(&mut append);
        String::from_utf8(bytes).unwrap()
    }

    #[test]
    fn scraper_pages_rules() {
        assert_eq!(
            dialog_game_title(b"/roms/nes/Super Mario.nes"),
            b"SUPER MARIO.NES"
        );
        assert_eq!(
            dialog_system_title(b"Nintendo Entertainment System"),
            b"NINTENDO ENTERTAINMENT SYSTEM"
        );
        let full = dialog_placement(1920.0, 1080.0, true);
        assert_eq!(
            full,
            DialogPlacement {
                width: 1920.0,
                height: 1080.0,
                x: 0.0,
                y: 0.0
            }
        );
        let small = dialog_placement(1000.0, 800.0, false);
        assert_eq!((small.width, small.height), (900.0, 680.0));
        assert_eq!((small.x, small.y), (50.0, 60.0));
        let rows = dialog_rows(500.0, 30.0, 20.0, 50.0);
        assert_eq!(rows.row0, 0.04);
        assert_eq!(rows.row1, 30.0 / 500.0);
        assert_eq!(rows.row3, 20.0 / 500.0);
        assert_eq!(rows.row6, 50.0 / 500.0);
        assert_eq!(rows.row2, 0.04);
        assert_eq!(rows.row4, 0.04);

        let full_start = start_placement(1920.0, 1080.0, 600.0, 400.0, 1920.0, true);
        assert_eq!(full_start, StartPlacement { x: 660.0, y: 340.0 });
        let window_start = start_placement(1920.0, 1080.0, 600.0, 400.0, 800.0, false);
        assert_eq!(window_start, StartPlacement { x: 100.0, y: 162.0 });

        assert_eq!(start_step(true), StartStep::WarnPlatforms);
        assert_eq!(start_step(false), StartStep::Scrape);
        assert_eq!(run_step(true), RunStep::AskStop);
        assert_eq!(run_step(false), RunStep::Start);
        assert_eq!(results_step(true), ResultsStep::NoGames);
        assert_eq!(results_step(false), ResultsStep::Start);
        assert_eq!(start_key(true, true, true), StartKey::Close);
        assert_eq!(start_key(false, true, true), StartKey::CloseAll);
        assert_eq!(start_key(true, true, false), StartKey::None);
        assert_eq!(start_key(false, false, true), StartKey::None);

        assert_eq!(start_platform_warning().text, "WARNING: SOME OF YOUR SELECTED SYSTEMS DO NOT HAVE A PLATFORM SET. RESULTS MAY BE FOR DIFFERENT SYSTEMS!\nCONTINUE ANYWAY?");
        assert_eq!(
            start_running_question().text,
            "SCRAPING IS RUNNING. DO YOU WANT TO STOP IT?"
        );
        assert_eq!(start_no_games().text, "NO GAMES FIT THAT CRITERIA.");
        assert!(system_included(b"nes", true, b""));
        assert!(system_included(b"nes", true, b"nes"));
        assert!(!system_included(b"nes", true, b"snes"));
        assert!(!system_included(b"nes", false, b""));
        assert_eq!(search_progress(1, 3), 33);
        assert_eq!(search_progress(3, 3), 100);
        assert_eq!(search_progress(2, 0), 0);
        assert_eq!(text(|out| search_wait_text(33, out)), "_PLEASE WAIT 33%");
    }

    struct AccountTexts {
        plural: Option<(Plural, i32)>,
    }

    impl Texts for AccountTexts {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            if is_translated {
                b"NON CONFIGURE".to_vec()
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, plural: Plural, count: i32) -> Vec<u8> {
            self.plural = Some((plural, count));
            b"%i COMPTE(S) SUR %i".to_vec()
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn the_accounts_count_what_is_configured() {
        let mut texts = AccountTexts { plural: None };
        assert_eq!(accounts_state(&[], &mut texts), b"NON CONFIGURE");
        assert_eq!(texts.plural, None);
        assert_eq!(accounts_state(&[0, 0, 0], &mut texts), b"NON CONFIGURE");
        assert_eq!(texts.plural, None);
        assert_eq!(
            accounts_state(&[1, 0, 1, 1, 0], &mut texts),
            "3 COMPTE(S) SUR 5".as_bytes()
        );
        assert_eq!(texts.plural, Some((Plural::Accounts, 3)));
        texts.plural = None;
        assert_eq!(
            accounts_state(&[1, 1], &mut texts),
            "2 COMPTE(S) SUR 2".as_bytes()
        );
        assert_eq!(texts.plural, Some((Plural::Accounts, 2)));
    }

    #[test]
    fn the_box_list_skips_the_image_and_empty_values() {
        assert_eq!(box_choice(b"", b"ss"), BoxChoice::Ignore);
        assert_eq!(box_choice(b"ss", b"ss"), BoxChoice::Remove);
        assert_eq!(box_choice(b"box-2D", b"ss"), BoxChoice::Add);
        assert_eq!(box_choice(b"ss", b""), BoxChoice::Add);
    }

    #[test]
    fn the_media_and_site_needs_of_the_scraper_page() {
        assert!(media_enabled(1 << 2, 2));
        assert!(!media_enabled(1 << 2, 3));
        assert!(media_enabled(1 << 31, 31));
        assert!(!media_enabled(u32::MAX, 32));
        assert!(need_available(true, false, b"Steam", 0, b"Steam", 0));
        assert!(!need_available(
            true,
            false,
            b"Steam",
            0,
            b"ScreenScraper",
            0
        ));
        assert!(need_available(false, true, b"", 2, b"Steam", 1 << 2));
        assert!(!need_available(false, true, b"", 2, b"Steam", 1 << 1));
        assert!(!need_available(false, false, b"", 2, b"Steam", u32::MAX));
    }

    #[test]
    fn only_the_scrapable_systems_are_asked_their_platform() {
        use std::cell::Cell;
        let asked = Cell::new(0);
        let check = |game, collection, ignore| {
            system_scrapable(game, collection, ignore, || {
                asked.set(asked.get() + 1);
                true
            })
        };
        assert!(check(true, false, false));
        assert_eq!(asked.get(), 1);
        assert!(!check(false, false, false));
        assert!(!check(true, true, false));
        assert!(!check(true, false, true));
        assert_eq!(asked.get(), 1);
        assert!(!system_scrapable(true, false, false, || false));
    }

    struct FakeSystemHost {
        game_list: bool,
        system: Option<&'static [u8]>,
        group: bool,
        cursor: CursorSystem,
        log: Cell<usize>,
    }

    impl SystemHost for FakeSystemHost {
        fn is_game_list(&self) -> bool {
            self.log.set(self.log.get() + 1);
            self.game_list
        }
        fn system_name(&self) -> Option<Vec<u8>> {
            self.log.set(self.log.get() + 1);
            self.system.map(|name| name.to_vec())
        }
        fn is_group_system(&self) -> bool {
            self.log.set(self.log.get() + 1);
            self.group
        }
        fn cursor_system(&self) -> CursorSystem {
            self.log.set(self.log.get() + 1);
            self.cursor.clone()
        }
    }

    #[test]
    fn the_group_system_gives_its_cursor_system() {
        let host = |game_list, system, group, cursor| FakeSystemHost {
            game_list,
            system,
            group,
            cursor,
            log: Cell::new(0),
        };
        assert_eq!(
            current_system(&host(false, Some(b"nes"), false, CursorSystem::NoCursor)),
            None
        );
        assert_eq!(
            current_system(&host(true, None, false, CursorSystem::NoCursor)),
            None
        );
        assert_eq!(
            current_system(&host(true, Some(b"nes"), false, CursorSystem::NoCursor)),
            Some(b"nes".to_vec())
        );
        assert_eq!(
            current_system(&host(true, Some(b"sega"), true, CursorSystem::NoCursor)),
            Some(b"sega".to_vec())
        );
        assert_eq!(
            current_system(&host(true, Some(b"sega"), true, CursorSystem::NoSystem)),
            None
        );
        assert_eq!(
            current_system(&host(
                true,
                Some(b"sega"),
                true,
                CursorSystem::Named(b"megadrive".to_vec())
            )),
            Some(b"megadrive".to_vec())
        );
        let non_group = host(
            true,
            Some(b"nes"),
            false,
            CursorSystem::Named(b"other".to_vec()),
        );
        assert_eq!(current_system(&non_group), Some(b"nes".to_vec()));
        assert_eq!(non_group.log.get(), 3);
    }
}
