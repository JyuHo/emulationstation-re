//! What ES knows about a game or a folder: the values of its fields, as `gamelist.xml` has them.

use crate::case::lower;
use crate::numbers::to_float;
use crate::path::create_relative;
use crate::text::trim;
use crate::xml_tree::{elements, Tree};

/// The numbers are those of `MetaDataType`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Text,
    Integer,
    Float,
    Boolean,
    LongText,
    /// Kept relative to the folder of the system.
    Path,
    Rating,
    Date,
    Time,
    List,
}

/// The numbers are those of `MetaDataId`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Id {
    Name,
    SortName,
    Desc,
    Emulator,
    Core,
    Image,
    Video,
    Marquee,
    Thumbnail,
    Rating,
    ReleaseDate,
    Developer,
    Publisher,
    Genre,
    ArcadeSystemName,
    Players,
    Favorite,
    Hidden,
    KidGame,
    PlayCount,
    LastPlayed,
    Crc32,
    Md5,
    GameTime,
    Language,
    Region,
    FanArt,
    TitleShot,
    Cartridge,
    Map,
    Manual,
    BoxArt,
    Wheel,
    Mix,
    CheevosHash,
    CheevosId,
    ScraperId,
    BoxBack,
    Magazine,
    GenreIds,
    Family,
    Bezel,
    Tags,
    MultiDisk,
    ParentGame,
    DefaultVersion,
}

pub const COUNT: usize = Id::DefaultVersion as usize + 1;

pub struct Field {
    pub id: Id,
    /// The name of the element in `gamelist.xml`.
    pub key: &'static str,
    pub kind: Kind,
    pub default: &'static str,
    /// The scrapers do not change it.
    pub is_statistic: bool,
    pub is_for_folders: bool,
    /// It is an attribute, not an element.
    pub is_attribute: bool,
}

const fn field(id: Id, key: &'static str, kind: Kind) -> Field {
    Field {
        id,
        key,
        kind,
        default: "",
        is_statistic: false,
        is_for_folders: false,
        is_attribute: false,
    }
}

impl Field {
    const fn default(mut self, value: &'static str) -> Self {
        self.default = value;
        self
    }

    const fn statistic(mut self) -> Self {
        self.is_statistic = true;
        self
    }

    const fn folders(mut self) -> Self {
        self.is_for_folders = true;
        self
    }

    const fn attribute(mut self) -> Self {
        self.is_attribute = true;
        self
    }
}

/// In the order of the editor and of the file.
pub static FIELDS: [Field; COUNT] = [
    field(Id::Name, "name", Kind::Text).folders(),
    field(Id::Desc, "desc", Kind::LongText).folders(),
    field(Id::Genre, "genre", Kind::Text),
    field(Id::Tags, "tags", Kind::Text).folders(),
    field(Id::SortName, "sortname", Kind::Text).folders(),
    // a statistic, so that the editor does not show it as the other ones
    field(Id::Emulator, "emulator", Kind::List).statistic(),
    field(Id::Core, "core", Kind::List).statistic(),
    field(Id::Image, "image", Kind::Path).folders(),
    field(Id::Video, "video", Kind::Path),
    field(Id::Marquee, "marquee", Kind::Path).folders(),
    field(Id::Thumbnail, "thumbnail", Kind::Path),
    field(Id::FanArt, "fanart", Kind::Path).folders(),
    field(Id::TitleShot, "titleshot", Kind::Path).folders(),
    field(Id::Manual, "manual", Kind::Path).folders(),
    field(Id::Magazine, "magazine", Kind::Path).folders(),
    field(Id::Map, "map", Kind::Path).folders(),
    field(Id::Bezel, "bezel", Kind::Path).folders(),
    // medias that can be neither scraped nor edited
    field(Id::Cartridge, "cartridge", Kind::Path)
        .statistic()
        .folders(),
    field(Id::BoxArt, "boxart", Kind::Path)
        .statistic()
        .folders(),
    field(Id::BoxBack, "boxback", Kind::Path).folders(),
    field(Id::Wheel, "wheel", Kind::Path).statistic().folders(),
    field(Id::Mix, "mix", Kind::Path).statistic().folders(),
    field(Id::Rating, "rating", Kind::Rating).default("0.000000"),
    field(Id::ReleaseDate, "releasedate", Kind::Date).default("not-a-date-time"),
    field(Id::Developer, "developer", Kind::Text),
    field(Id::Publisher, "publisher", Kind::Text),
    field(Id::Family, "family", Kind::Text),
    // found from the genre: it is not in the file
    field(Id::GenreIds, "genres", Kind::Text),
    field(Id::ArcadeSystemName, "arcadesystemname", Kind::Text),
    field(Id::Players, "players", Kind::Text),
    field(Id::Favorite, "favorite", Kind::Boolean).default("false"),
    field(Id::Hidden, "hidden", Kind::Boolean)
        .default("false")
        .folders(),
    field(Id::KidGame, "kidgame", Kind::Boolean).default("false"),
    field(Id::PlayCount, "playcount", Kind::Integer)
        .default("0")
        .statistic(),
    field(Id::LastPlayed, "lastplayed", Kind::Time)
        .default("0")
        .statistic(),
    field(Id::Crc32, "crc32", Kind::Text).statistic(),
    field(Id::Md5, "md5", Kind::Text).statistic(),
    field(Id::GameTime, "gametime", Kind::Integer)
        .default("0")
        .statistic(),
    field(Id::Language, "lang", Kind::Text),
    field(Id::Region, "region", Kind::Text),
    field(Id::CheevosHash, "cheevosHash", Kind::Text).statistic(),
    field(Id::CheevosId, "cheevosId", Kind::Integer).statistic(),
    field(Id::ScraperId, "id", Kind::Integer)
        .statistic()
        .attribute(),
    field(Id::MultiDisk, "multidisk", Kind::Text).statistic(),
    field(Id::ParentGame, "parent", Kind::Path),
    field(Id::DefaultVersion, "defaultversion", Kind::Path).statistic(),
];

/// The place in [`FIELDS`] of each id.
static PLACES: [u8; COUNT] = {
    let mut places = [u8::MAX; COUNT];
    let mut at = 0;
    while at < COUNT {
        places[FIELDS[at].id as usize] = at as u8;
        at += 1;
    }
    places
};

/// The field that has this number.
pub fn from_number(id: usize) -> Option<&'static Field> {
    PLACES.get(id).map(|at| &FIELDS[usize::from(*at)])
}

fn of(id: Id) -> &'static Field {
    &FIELDS[usize::from(PLACES[id as usize])]
}

pub fn find(key: &[u8]) -> Option<&'static Field> {
    FIELDS.iter().find(|field| field.key.as_bytes() == key)
}

/// Whether the field with this number is a path to a media.
pub fn is_path(id: usize) -> bool {
    from_number(id).is_some_and(|field| field.kind == Kind::Path)
}

/// The scrapers whose dates are kept. Their places are their numbers.
const SCRAPERS: [&str; 7] = [
    "ScreenScraper",
    "TheGamesDB",
    "HfsDB",
    "ArcadeDB",
    "IGDB",
    "Steam",
    "SteamGridDB",
];

fn scraper(name: &[u8]) -> Option<u8> {
    let at = SCRAPERS.iter().position(|known| known.as_bytes() == name)?;
    u8::try_from(at).ok()
}

/// What depends on the disk or on the time zone.
pub trait Host {
    fn home(&self) -> &[u8];
    /// The whole path of a file of the gamelist of `folder`.
    fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8>;
    fn exists(&self, path: &[u8]) -> bool;
    /// Seconds since 1970 of a local date, or 0 if it is wrong.
    fn time(&self, text: &[u8]) -> i64;
    fn date(&self, time: i64) -> Vec<u8>;
}

#[derive(Clone)]
struct Unknown {
    name: Box<[u8]>,
    value: Box<[u8]>,
    is_element: bool,
}

const NONE: u8 = u8::MAX;

#[derive(Clone)]
pub struct Metadata {
    name: Box<[u8]>,
    /// Where each field is in `values`: a game only has some of them, and there can be 100,000 games.
    places: [u8; COUNT],
    values: Vec<Box<[u8]>>,
    /// What other programs wrote in the file: it is kept.
    unknown: Vec<Unknown>,
    /// The last time that each scraper found the game, in the order of their numbers.
    scraped: Vec<(u8, i64)>,
    pub was_changed: bool,
}

impl Default for Metadata {
    fn default() -> Self {
        Self {
            name: Box::default(),
            places: [NONE; COUNT],
            values: Vec::new(),
            unknown: Vec::new(),
            scraped: Vec::new(),
            was_changed: false,
        }
    }
}

/// What a scraper can change.
#[derive(Clone, Copy)]
pub struct Import {
    /// Replaces a name or a description that the game already has.
    pub names: bool,
    pub descriptions: bool,
    /// The fields to leave alone: one bit for each id.
    pub skipped: u64,
}

impl Metadata {
    pub fn name(&self) -> &[u8] {
        &self.name
    }

    fn stored(&self, id: Id) -> Option<&[u8]> {
        let place = self.places[id as usize];
        self.values.get(usize::from(place)).map(|value| &value[..])
    }

    /// The value as the file has it: a path can be relative.
    pub fn get(&self, id: Id) -> &[u8] {
        if id == Id::Name {
            return &self.name;
        }
        let stored = self.stored(id);
        stored.unwrap_or_else(|| of(id).default.as_bytes())
    }

    /// The value, with the whole path of a file of `folder`.
    pub(crate) fn whole(&self, id: Id, folder: Option<&[u8]>, host: &impl Host) -> Vec<u8> {
        match folder {
            Some(folder) if of(id).kind == Kind::Path && self.stored(id).is_some() => {
                host.resolve(self.get(id), folder)
            }
            _ => self.get(id).to_vec(),
        }
    }

    /// `folder` is the one of the system, once the game is in one. False if the game already had this value.
    pub fn set(&mut self, id: Id, value: &[u8], folder: Option<&[u8]>, home: &[u8]) -> bool {
        if id == Id::Name {
            if *self.name == *value {
                return false;
            }
            self.name = value.into();
            self.was_changed = true;
            return true;
        }

        let stored = self.stored(id);
        if stored == Some(value) {
            return false;
        }
        // an empty value is only kept to replace another one
        if stored.is_some() || !value.is_empty() {
            let value = match folder {
                Some(folder) if of(id).kind == Kind::Path => {
                    create_relative(value, folder, home).into()
                }
                _ => without_spaces(value).into(),
            };
            self.store(id, value);
        }
        self.was_changed = true;
        true
    }

    fn store(&mut self, id: Id, value: Box<[u8]>) {
        let place = &mut self.places[id as usize];
        if let Some(stored) = self.values.get_mut(usize::from(*place)) {
            *stored = value;
        } else {
            *place = self.values.len() as u8; // at most one for each id
            self.values.push(value);
        }
    }

    /// Reads the element of a game or of a folder. With `checks_medias`, the main medias that do not exist are
    /// left out. True if the game changed of parent.
    pub fn load(
        &mut self,
        tree: &Tree,
        node: u32,
        folder: &[u8],
        checks_medias: bool,
        host: &impl Host,
    ) -> bool {
        self.unknown.clear();
        self.scraped.clear();
        let mut has_new_parent = false;
        let mut hash = None;

        for element in elements(tree, node) {
            let name = tree.name(element);
            if name == b"scrap" {
                self.load_scraped(tree, element, host);
                continue;
            }
            let value = tree.text(element);
            let Some(field) = find(name) else {
                match name {
                    b"hash" => hash = hash.or(Some(value)),
                    b"path" => {}
                    _ => self.keep_unknown(name, value, true),
                }
                continue;
            };
            if field.is_attribute || field.id == Id::GenreIds {
                continue;
            }
            let is_main_media = matches!(
                field.id,
                Id::Image | Id::Thumbnail | Id::Marquee | Id::Video
            );
            if checks_medias
                && is_main_media
                && !value.is_empty()
                && !host.exists(&host.resolve(value, folder))
            {
                continue;
            }
            has_new_parent |= self.load_value(field, value, folder, host);
        }

        for (name, value) in tree.attributes(node) {
            match find(name) {
                None => self.keep_unknown(name, value, false),
                Some(field) if field.is_attribute => {
                    self.load_value(field, value, folder, host);
                }
                Some(_) => {}
            }
        }

        // the old name of the checksum
        if let Some(hash) = hash.filter(|_| self.get(Id::Crc32).is_empty()) {
            self.set(Id::Crc32, hash, Some(folder), host.home());
        }
        has_new_parent
    }

    fn load_value(&mut self, field: &Field, value: &[u8], folder: &[u8], host: &impl Host) -> bool {
        if field.id == Id::Name {
            self.name = value.into();
            return false;
        }
        if value == field.default.as_bytes() {
            return false;
        }
        let changed = if field.kind == Kind::Boolean {
            self.set(field.id, &lower(value), Some(folder), host.home())
        } else {
            self.set(field.id, value, Some(folder), host.home())
        };
        changed && field.id == Id::ParentGame
    }

    fn load_scraped(&mut self, tree: &Tree, element: u32, host: &impl Host) {
        let attribute = |name: &[u8]| tree.attribute(element, name).unwrap_or_default();
        let date = attribute(b"date");
        if date.is_empty() {
            return;
        }
        let time = host.time(date);
        if time > 0 {
            self.keep_scraped(attribute(b"name"), time);
        }
    }

    fn keep_unknown(&mut self, name: &[u8], value: &[u8], is_element: bool) {
        if !value.is_empty() {
            self.unknown.push(Unknown {
                name: name.into(),
                value: value.into(),
                is_element,
            });
        }
    }

    fn keep_scraped(&mut self, name: &[u8], time: i64) -> bool {
        let Some(number) = scraper(name) else {
            return false;
        };
        match self.scraped.binary_search_by_key(&number, |item| item.0) {
            Ok(at) => self.scraped[at].1 = time,
            Err(at) => self.scraped.insert(at, (number, time)),
        }
        true
    }

    /// Nothing for a scraper whose dates are not kept.
    pub fn set_scraped(&mut self, name: &[u8], time: i64) {
        if self.keep_scraped(name, time) {
            self.was_changed = true;
        }
    }

    pub fn scraped(&self, name: &[u8]) -> Option<i64> {
        let number = scraper(name)?;
        let found = self.scraped.iter().find(|item| item.0 == number);
        found.map(|item| item.1)
    }

    /// Writes the fields in the element of the game. The paths become relative to `folder`, or whole ones if
    /// `whole_from` is the folder of the system.
    pub fn save(
        &self,
        tree: &mut Tree,
        node: u32,
        keeps_defaults: bool,
        folder: &[u8],
        whole_from: Option<&[u8]>,
        host: &impl Host,
    ) {
        for field in &FIELDS {
            if field.id == Id::Name {
                add(tree, node, b"name", &self.name);
                continue;
            }
            let Some(value) = self.stored(field.id) else {
                continue;
            };
            let is_default = value == field.default.as_bytes();
            if field.id == Id::GenreIds || (is_default && !keeps_defaults) {
                continue;
            }
            let value = match whole_from {
                _ if field.kind != Kind::Path => value.into(),
                Some(system) => host.resolve(value, system).into(),
                None => create_relative(value, folder, host.home()),
            };
            if field.is_attribute {
                tree.add_attribute(node, field.key.as_bytes(), &value);
            } else {
                add(tree, node, field.key.as_bytes(), &value);
            }
        }

        for unknown in &self.unknown {
            if unknown.is_element {
                add(tree, node, &unknown.name, &unknown.value);
            } else {
                tree.add_attribute(node, &unknown.name, &unknown.value);
            }
        }

        for (number, time) in &self.scraped {
            let element = tree.append(node, b"scrap");
            let name = SCRAPERS[usize::from(*number)];
            tree.add_attribute(element, b"name", name.as_bytes());
            tree.add_attribute(element, b"date", &host.date(*time));
        }
    }

    /// Takes what a scraper found. The folders are those of the systems of both games.
    pub fn import(
        &mut self,
        source: &Self,
        import: Import,
        folder: Option<&[u8]>,
        source_folder: Option<&[u8]>,
        host: &impl Host,
    ) {
        for field in &FIELDS {
            let id = field.id;
            let is_scraped = !field.is_statistic || id == Id::ScraperId;
            let is_skipped = import.skipped & (1 << id as u64) != 0;
            if !is_scraped || is_skipped || !can_import(id) {
                continue;
            }
            let is_kept = match id {
                Id::Name => !import.names && !self.name.is_empty(),
                Id::Desc => !import.descriptions && !self.get(id).is_empty(),
                Id::Rating => to_float(source.get(id)) < 0.0,
                _ => false,
            };
            if is_kept {
                continue;
            }
            let value = source.whole(id, source_folder, host);
            if value.is_empty() && field.kind == Kind::Path {
                continue;
            }
            self.set(id, &value, folder, host.home());
        }

        if source.name.starts_with(b"ZZZ(notgame)") {
            self.set(Id::Hidden, b"true", folder, host.home());
        }
    }
}

fn add(tree: &mut Tree, node: u32, name: &[u8], value: &[u8]) {
    let element = tree.append(node, name);
    tree.set_text(element, value);
}

/// Only trims a text that has spaces at both ends.
pub(crate) fn without_spaces(value: &[u8]) -> &[u8] {
    let is_space = |byte: Option<&u8>| matches!(byte, Some(b' ' | b'\t' | b'\r' | b'\n'));
    if is_space(value.first()) && is_space(value.last()) {
        trim(value)
    } else {
        value
    }
}

/// What the scrapers do not give, or what belongs to the user.
fn can_import(id: Id) -> bool {
    !matches!(
        id,
        Id::KidGame
            | Id::Tags
            | Id::Region
            | Id::Language
            | Id::Favorite
            | Id::Hidden
            | Id::Emulator
            | Id::Core
            | Id::ParentGame
            | Id::SortName
    )
}

/// The settings that tell which medias a scraper may replace, as `es_settings.cfg` gives them.
pub trait ScraperSettings {
    fn string(&self, key: &[u8]) -> Vec<u8>;
    fn boolean(&self, key: &[u8]) -> bool;
}

/// The fields that ScreenScraper must not replace, one bit for each [`Id`]. Other scrapers leave all of them.
pub fn skipped_scraped_medias(settings: &impl ScraperSettings) -> u64 {
    if settings.string(b"Scraper") != b"ScreenScraper" {
        return 0;
    }

    let mut skipped = 0u64;
    let mut skip_unless = |wanted: bool, id: Id| {
        if !wanted {
            skipped |= 1u64 << id as u64;
        }
    };
    skip_unless(!settings.string(b"ScrapperImageSrc").is_empty(), Id::Image);
    skip_unless(
        !settings.string(b"ScrapperThumbSrc").is_empty(),
        Id::Thumbnail,
    );
    skip_unless(!settings.string(b"ScrapperLogoSrc").is_empty(), Id::Marquee);
    skip_unless(settings.boolean(b"ScrapeVideos"), Id::Video);
    skip_unless(settings.boolean(b"ScrapeFanart"), Id::FanArt);
    skip_unless(settings.boolean(b"ScrapeBoxBack"), Id::BoxBack);
    skip_unless(settings.boolean(b"ScrapeTitleShot"), Id::TitleShot);
    skip_unless(settings.boolean(b"ScrapeMap"), Id::Map);
    skip_unless(settings.boolean(b"ScrapeManual"), Id::Manual);
    skipped
}

/// The genre read from the genre ids, or the genre field of the game when it is empty.
pub fn genre_with_fallback(metadata: &Metadata, resolved: &[u8]) -> Vec<u8> {
    if resolved.is_empty() {
        metadata.get(Id::Genre).to_vec()
    } else {
        resolved.to_vec()
    }
}

/// The sort name of the game, or its display name when it has none.
pub fn sort_name_with_fallback(metadata: &Metadata, name: &[u8]) -> Vec<u8> {
    let stored = metadata.get(Id::SortName);
    if stored.is_empty() {
        name.to_vec()
    } else {
        stored.to_vec()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    struct TestHost;

    impl Host for TestHost {
        fn home(&self) -> &[u8] {
            b"/home/me"
        }
        fn resolve(&self, path: &[u8], folder: &[u8]) -> Vec<u8> {
            crate::path::resolve(path, folder, self.home()).0
        }
        fn exists(&self, path: &[u8]) -> bool {
            !path.ends_with(b"missing.png")
        }
        fn time(&self, text: &[u8]) -> i64 {
            i64::from(crate::numbers::to_integer(text))
        }
        fn date(&self, time: i64) -> Vec<u8> {
            time.to_string().into_bytes()
        }
    }

    const FOLDER: &[u8] = b"/roms/snes";

    fn load(xml: &str, checks_medias: bool) -> (Metadata, bool) {
        let (tree, error) = Tree::parse(xml.as_bytes().to_vec(), false);
        assert!(error.is_none());
        let mut game = Metadata::default();
        let node = tree.first_child(0);
        let has_parent = game.load(&tree, node, FOLDER, checks_medias, &TestHost);
        (game, has_parent)
    }

    fn save(game: &Metadata, whole_from: Option<&[u8]>) -> String {
        let mut tree = Tree::default();
        let node = tree.append(0, b"game");
        game.save(&mut tree, node, false, FOLDER, whole_from, &TestHost);
        String::from_utf8(tree.to_xml(b"")).expect("UTF-8")
    }

    #[test]
    fn fields() {
        for id in 0..COUNT {
            let field = from_number(id).expect("each id has a field");
            assert_eq!(field.id as usize, id);
            assert_eq!(
                find(field.key.as_bytes()).map(|found| found.id),
                Some(field.id)
            );
        }
        assert!(from_number(COUNT).is_none());
        assert!(find(b"path").is_none());
    }

    #[test]
    fn values() {
        let mut game = Metadata::default();
        assert_eq!(game.get(Id::Favorite), b"false");
        assert!(game.set(Id::Desc, b"", None, b""));
        assert!(game.was_changed && game.values.is_empty());

        assert!(game.set(Id::Desc, b" a text\n", None, b""));
        assert_eq!(game.get(Id::Desc), b"a text");
        assert!(!game.set(Id::Desc, b"a text", None, b""));
        game.set(Id::Desc, b" one side", None, b"");
        assert_eq!(game.get(Id::Desc), b" one side");

        // it is empty, no longer the default
        game.set(Id::Rating, b"0.5", None, b"");
        game.set(Id::Rating, b"", None, b"");
        assert_eq!(game.get(Id::Rating), b"");

        game.set(Id::Image, b"/roms/snes/a.png", None, b"");
        assert_eq!(game.get(Id::Image), b"/roms/snes/a.png");
        game.set(Id::Image, b"/roms/snes/b.png", Some(FOLDER), b"/home/me");
        assert_eq!(game.get(Id::Image), b"./b.png");
        game.set(Id::Image, b"/home/me/c.png", Some(FOLDER), b"/home/me");
        assert_eq!(game.get(Id::Image), b"~/c.png");
    }

    #[test]
    fn file() {
        let xml = "<game id=\"12\" source=\"other\"><path>./a.sfc</path><hash>12</hash><name>A</name>\
            <image>./a.png</image><favorite>TRUE</favorite><rating>0.000000</rating><genres>3</genres>\
            <mine>kept</mine><empty/><scrap name=\"TheGamesDB\" date=\"20\"/><scrap name=\"ScreenScraper\" date=\"10\"/>\
            <scrap name=\"Other\" date=\"10\"/><scrap name=\"HfsDB\" date=\"bad\"/></game>";
        let (game, has_parent) = load(xml, false);
        assert!(!has_parent && game.was_changed);
        assert_eq!(game.scraped(b"ScreenScraper"), Some(10));
        assert_eq!(game.scraped(b"HfsDB"), None);
        assert_eq!(
            save(&game, None).split_once('\n').expect("a declaration").1.replace('\n', ""),
            "<game id=\"12\" source=\"other\"><name>A</name><image>./a.png</image><favorite>true</favorite><crc32>12</crc32>\
             <mine>kept</mine><scrap name=\"ScreenScraper\" date=\"10\" /><scrap name=\"TheGamesDB\" date=\"20\" /></game>"
        );
        assert!(save(&game, Some(FOLDER)).contains("<image>/roms/snes/a.png</image>"));
        assert!(load("<game><parent>./b.sfc</parent></game>", false).1);
    }

    #[test]
    fn missing_medias() {
        let xml = "<game><image>./missing.png</image><fanart>./missing.png</fanart></game>";
        for (checks, image) in [(true, &b""[..]), (false, b"./missing.png")] {
            let game = load(xml, checks).0;
            assert_eq!(game.get(Id::Image), image);
            assert_eq!(game.get(Id::FanArt), b"./missing.png");
        }
    }

    #[test]
    fn scraping() {
        let mut found = Metadata::default();
        for (id, value) in [
            (Id::Name, "ZZZ(notgame) New"),
            (Id::Desc, "new"),
            (Id::Rating, "-1"),
            (Id::Video, "/roms/snes/v.mp4"),
            (Id::Map, "/roms/snes/m.png"),
            (Id::Favorite, "true"),
            (Id::ScraperId, "5"),
            (Id::PlayCount, "9"),
        ] {
            found.set(id, value.as_bytes(), None, b"");
        }
        let mut game = load(
            "<game><name>Old</name><image>./a.png</image><rating>0.5</rating></game>",
            false,
        )
        .0;
        let import = Import {
            names: false,
            descriptions: false,
            skipped: 1 << Id::Map as u64,
        };
        game.import(&found, import, Some(FOLDER), None, &TestHost);
        for (id, value) in [
            (Id::Name, "Old"),
            (Id::Desc, "new"),
            (Id::Rating, "0.5"),
            (Id::Image, "./a.png"),
            (Id::Video, "./v.mp4"),
            (Id::Map, ""),
            (Id::Favorite, "false"),
            (Id::Hidden, "true"),
            (Id::ScraperId, "5"),
            (Id::PlayCount, "0"),
        ] {
            assert_eq!(game.get(id), value.as_bytes(), "{id:?}");
        }
    }
    #[test]
    fn media_path_fields() {
        assert!(is_path(Id::Image as usize));
        assert!(is_path(Id::Manual as usize));
        assert!(!is_path(Id::Name as usize));
        assert!(!is_path(Id::Desc as usize));
        assert!(!is_path(COUNT));
    }

    struct Settings {
        values: Vec<(Vec<u8>, Vec<u8>)>,
        calls: std::cell::RefCell<Vec<Vec<u8>>>,
    }

    impl Settings {
        fn new(values: &[(&str, &str)]) -> Self {
            Settings {
                values: values
                    .iter()
                    .map(|(key, value)| (key.as_bytes().to_vec(), value.as_bytes().to_vec()))
                    .collect(),
                calls: std::cell::RefCell::new(Vec::new()),
            }
        }
        fn get(&self, key: &[u8]) -> Vec<u8> {
            self.calls.borrow_mut().push(key.to_vec());
            self.values
                .iter()
                .find(|(name, _)| name == key)
                .map_or_else(Vec::new, |(_, value)| value.clone())
        }
    }

    impl ScraperSettings for Settings {
        fn string(&self, key: &[u8]) -> Vec<u8> {
            self.get(key)
        }
        fn boolean(&self, key: &[u8]) -> bool {
            self.get(key).as_slice() == b"true"
        }
    }

    #[test]
    fn skipped_medias_of_screenscraper() {
        let other = Settings::new(&[("Scraper", "TheGamesDB"), ("ScrapperImageSrc", "x")]);
        assert_eq!(skipped_scraped_medias(&other), 0);
        assert_eq!(*other.calls.borrow(), [b"Scraper".to_vec()]);

        let all = Settings::new(&[
            ("Scraper", "ScreenScraper"),
            ("ScrapperImageSrc", "image"),
            ("ScrapperThumbSrc", "thumb"),
            ("ScrapperLogoSrc", "logo"),
            ("ScrapeVideos", "true"),
            ("ScrapeFanart", "true"),
            ("ScrapeBoxBack", "true"),
            ("ScrapeTitleShot", "true"),
            ("ScrapeMap", "true"),
            ("ScrapeManual", "true"),
        ]);
        assert_eq!(skipped_scraped_medias(&all), 0);
        let calls = all.calls.borrow();
        let keys: Vec<&[u8]> = calls.iter().map(Vec::as_slice).collect();
        assert_eq!(
            keys,
            [
                b"Scraper".as_slice(),
                b"ScrapperImageSrc".as_slice(),
                b"ScrapperThumbSrc".as_slice(),
                b"ScrapperLogoSrc".as_slice(),
                b"ScrapeVideos".as_slice(),
                b"ScrapeFanart".as_slice(),
                b"ScrapeBoxBack".as_slice(),
                b"ScrapeTitleShot".as_slice(),
                b"ScrapeMap".as_slice(),
                b"ScrapeManual".as_slice()
            ]
        );

        let none = Settings::new(&[("Scraper", "ScreenScraper")]);
        let expected = [
            Id::Image,
            Id::Thumbnail,
            Id::Marquee,
            Id::Video,
            Id::FanArt,
            Id::BoxBack,
            Id::TitleShot,
            Id::Map,
            Id::Manual,
        ]
        .iter()
        .fold(0u64, |mask, id| mask | (1 << *id as u64));
        assert_eq!(skipped_scraped_medias(&none), expected);

        let some = Settings::new(&[
            ("Scraper", "ScreenScraper"),
            ("ScrapperImageSrc", "image"),
            ("ScrapeVideos", "true"),
            ("ScrapeManual", "true"),
        ]);
        let expected = [
            Id::Thumbnail,
            Id::Marquee,
            Id::FanArt,
            Id::BoxBack,
            Id::TitleShot,
            Id::Map,
        ]
        .iter()
        .fold(0u64, |mask, id| mask | (1 << *id as u64));
        assert_eq!(skipped_scraped_medias(&some), expected);
    }

    #[test]
    fn genre_and_sort_name_fallbacks() {
        let mut game = Metadata::default();
        assert_eq!(genre_with_fallback(&game, b""), b"");
        game.set(Id::Genre, b"Action", None, b"");
        assert_eq!(genre_with_fallback(&game, b""), b"Action");
        assert_eq!(
            genre_with_fallback(&game, b"Action / Platform"),
            b"Action / Platform"
        );

        game.set(Id::SortName, b"Zelda", None, b"");
        assert_eq!(sort_name_with_fallback(&game, b"Name"), b"Zelda");
        let empty = Metadata::default();
        assert_eq!(sort_name_with_fallback(&empty, b"Name\xff"), b"Name\xff");
    }
}
