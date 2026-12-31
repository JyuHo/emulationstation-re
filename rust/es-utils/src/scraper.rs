//! The page of the scraper: the medias it can ask for, the games that it takes, and the accounts of the sites.

use crate::metadata::Id;
use crate::settings_page::{raw, tr, Label};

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
}
