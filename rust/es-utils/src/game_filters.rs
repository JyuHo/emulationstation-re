//! The filters of the lists of games: the values that the user can choose, those that are chosen, and which games
//! pass. The dynamic collections of the user are filters that are saved.

use crate::genre::Genres;
use crate::metadata::{Id, Metadata};
use crate::numbers::{to_float, to_integer};
use crate::search::{filter_score, relevance_score};
use crate::text::split;
use crate::xml_tree::{elements, Tree};
use std::collections::{BTreeMap, BTreeSet};

/// In the order of the menu, which is also the one of the numbers of `FilterIndexType`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Filter {
    Downloaded,
    Genre,
    Family,
    Players,
    Tag,
    Rating,
    Year,
    KidGame,
    Played,
    Language,
    Region,
    Favorite,
    Achievements,
    Vertical,
    LightGun,
    Wheel,
    HasMedia,
    MissingMedia,
    Trackball,
    Spinner,
    /// The publisher or the developer.
    Company,
}

const COUNT: usize = Filter::Company as usize + 1;

/// Each filter with its number, and its element in the file of a dynamic collection.
pub const FILTERS: [(Filter, i32, &str); COUNT] = [
    (Filter::Downloaded, -1, "downloaded"),
    (Filter::Genre, 1, "genre"),
    (Filter::Family, 2, "family"),
    (Filter::Players, 3, "players"),
    (Filter::Tag, 4, "tag"),
    (Filter::Rating, 5, "ratings"),
    (Filter::Year, 6, "year"),
    (Filter::KidGame, 7, "kidGame"),
    (Filter::Played, 9, "played"),
    (Filter::Language, 10, "lang"),
    (Filter::Region, 11, "region"),
    (Filter::Favorite, 12, "favorites"),
    (Filter::Achievements, 13, "cheevos"),
    (Filter::Vertical, 14, "vertical"),
    (Filter::LightGun, 15, "lightgun"),
    (Filter::Wheel, 16, "wheel"),
    (Filter::HasMedia, 17, "hasMedia"),
    (Filter::MissingMedia, 18, "missingMedia"),
    (Filter::Trackball, 19, "trackball"),
    (Filter::Spinner, 20, "spinner"),
    (Filter::Company, 21, "pubDev"),
];

pub fn from_number(number: i32) -> Option<Filter> {
    let found = FILTERS.iter().find(|filter| filter.1 == number);
    found.map(|filter| filter.0)
}

/// The filters whose answer is yes or no.
const YES_OR_NO: [Filter; 9] = [
    Filter::Favorite,
    Filter::KidGame,
    Filter::Played,
    Filter::Achievements,
    Filter::Vertical,
    Filter::LightGun,
    Filter::Wheel,
    Filter::Trackball,
    Filter::Spinner,
];

const MEDIAS: [&str; 15] = [
    "image",
    "video",
    "marquee",
    "thumbnail",
    "fanart",
    "titleshot",
    "manual",
    "magazine",
    "map",
    "bezel",
    "cartridge",
    "boxart",
    "boxback",
    "wheel",
    "mix",
];

const RATINGS: [&str; 5] = ["1 STAR", "2 STARS", "3 STARS", "4 STARS", "5 STARS"];

const UNKNOWN: &[u8] = b"UNKNOWN";

/// What only the rest of ES knows about a game.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Trait {
    Achievements,
    /// It is on the server of `RomM`, not on this device.
    Remote,
    Vertical,
    LightGun,
    Wheel,
    Trackball,
    Spinner,
    AnyMedia,
}

pub trait Host {
    fn has(&self, what: Trait) -> bool;
    /// Whether the file of this field exists.
    fn has_media(&self, key: &[u8]) -> bool;
}

pub struct Game<'a, H> {
    pub fields: &'a Metadata,
    pub name: &'a [u8],
    pub system: &'a [u8],
    /// Not a message in an empty list.
    pub is_game: bool,
    pub host: &'a H,
}

#[derive(Clone, Default)]
pub struct Filters {
    /// The values of the menu, with how many games have each of them.
    known: [BTreeMap<Vec<u8>, u32>; COUNT],
    chosen: [BTreeSet<Vec<u8>>; COUNT],
    /// A filter can be active without a chosen value that is known: then no game passes.
    is_active: [bool; COUNT],
    text: Vec<u8>,
    by_relevance: bool,
    /// The systems of a dynamic collection. All of them if it is empty.
    systems: BTreeSet<Vec<u8>>,
}

impl Filters {
    pub fn known(&self, filter: Filter) -> impl Iterator<Item = &[u8]> {
        self.known[filter as usize].keys().map(|value| &value[..])
    }

    pub fn chosen(&self, filter: Filter) -> impl Iterator<Item = &[u8]> {
        self.chosen[filter as usize].iter().map(|value| &value[..])
    }

    pub fn is_chosen(&self, filter: Filter, value: &[u8]) -> bool {
        self.chosen[filter as usize].contains(value)
    }

    pub fn is_active(&self, filter: Filter) -> bool {
        self.is_active[filter as usize]
    }

    pub fn text(&self) -> &[u8] {
        &self.text
    }

    /// With `by_relevance`, the games whose names look the most like the text are first.
    pub fn set_text(&mut self, text: &[u8], by_relevance: bool) {
        self.text = text.into();
        self.by_relevance = by_relevance;
    }

    pub fn is_by_relevance(&self) -> bool {
        self.by_relevance && !self.text.is_empty()
    }

    pub fn is_filtered(&self) -> bool {
        !self.text.is_empty() || !self.systems.is_empty() || self.is_active.contains(&true)
    }

    /// Only keeps the values that are known.
    pub fn choose(&mut self, filter: Filter, values: &[&[u8]]) {
        let known = &self.known[filter as usize];
        let values = values.iter().filter(|value| known.contains_key(**value));
        self.chosen[filter as usize] = values.map(|value| value.to_vec()).collect();
    }

    pub fn set_active(&mut self, filter: Filter, is_active: bool) {
        self.is_active[filter as usize] = is_active;
    }

    /// The systems and the known values stay.
    pub fn clear(&mut self) {
        self.set_text(b"", false);
        self.chosen = Default::default();
        self.is_active = Default::default();
    }

    /// Forgets the games too: only the values that do not depend on them are left.
    pub fn reset(&mut self, tags: &[&[u8]], has_downloads: bool) {
        self.clear();
        self.known = Default::default();
        let mut add = |filter: Filter, values: &[&[u8]]| {
            let values = values.iter().map(|value| (value.to_vec(), 1));
            self.known[filter as usize].extend(values);
        };
        for filter in YES_OR_NO {
            add(filter, &[b"FALSE", b"TRUE"]);
        }
        if has_downloads {
            add(Filter::Downloaded, &[b"FALSE", b"TRUE"]);
        }
        let medias = MEDIAS.map(str::as_bytes);
        add(Filter::HasMedia, &medias);
        add(Filter::MissingMedia, &medias);
        add(Filter::Rating, &RATINGS.map(str::as_bytes));
        add(Filter::Tag, tags);
    }

    /// Adds the values of the games of another list.
    pub fn import(&mut self, other: &Self) {
        for (known, others) in self.known.iter_mut().zip(&other.known) {
            for (value, count) in others {
                *known.entry(value.clone()).or_default() += count;
            }
        }
    }

    /// Takes everything but the systems.
    pub fn copy(&mut self, other: &Self) {
        let systems = std::mem::take(&mut self.systems);
        self.clone_from(other);
        self.systems = systems;
    }

    pub fn has_system(&self, system: &[u8]) -> bool {
        self.systems.is_empty() || self.systems.contains(system)
    }

    pub fn choose_system(&mut self, system: &[u8], is_chosen: bool) {
        if is_chosen {
            self.systems.insert(system.into());
        } else {
            self.systems.remove(system);
        }
    }

    pub fn clear_systems(&mut self) {
        self.systems.clear();
    }

    /// Adds the values of a game to the menu, or takes them out.
    pub fn index(&mut self, game: &Metadata, genres: Option<&Genres>, is_removed: bool) {
        let mut change = |filter: Filter, value: &[u8]| {
            let known = &mut self.known[filter as usize];
            if !is_removed {
                *known.entry(value.into()).or_default() += 1;
            } else if let Some(count) = known.get_mut(value) {
                *count = count.saturating_sub(1);
                if *count == 0 {
                    known.remove(value);
                }
            }
        };

        for genre in genre_ids(game, genres) {
            change(Filter::Genre, genre.to_string().as_bytes());
        }
        for (filter, value) in [
            (Filter::Family, upper(game.get(Id::Family))),
            (Filter::Company, company(game)),
            (Filter::Company, other_company(game)),
            (Filter::Year, year(game).to_vec()),
        ] {
            if !value.is_empty() && value != UNKNOWN {
                change(filter, &value);
            }
        }
        for (filter, id) in [
            (Filter::Language, Id::Language),
            (Filter::Region, Id::Region),
        ] {
            split(&known_upper(game.get(id)), b',', false, |value| {
                change(filter, value);
            });
        }

        let players = &mut self.known[Filter::Players as usize];
        if !is_removed && players.is_empty() {
            players.extend((1..10).map(|count| (count.to_string().into_bytes(), 1)));
        }
    }

    /// 0 if the filters hide the game. With a search, how far the name is from it: the smallest is the best.
    pub fn score<H: Host>(&self, game: &Game<H>, genres: Option<&Genres>, has_pinyin: bool) -> i32 {
        if !self.has_system(game.system) {
            return 0;
        }
        if !self.is_filtered() {
            return 1;
        }
        let mut active = FILTERS.iter().map(|filter| filter.0);
        if !active.all(|filter| !self.is_active(filter) || self.passes(filter, game, genres)) {
            return 0;
        }
        match (self.text.is_empty(), self.by_relevance) {
            (true, _) => 1,
            (false, true) => relevance_score(game.name, &self.text),
            (false, false) => filter_score(game.name, &self.text, has_pinyin),
        }
    }

    fn passes<H: Host>(&self, filter: Filter, game: &Game<H>, genres: Option<&Genres>) -> bool {
        let fields = game.fields;
        let chosen = |value: &[u8]| self.is_chosen(filter, value);
        let any = |list: &[u8]| {
            let mut found = false;
            split(list, b',', false, |value| found |= chosen(value));
            found
        };
        let answers = |is_true: bool| chosen(if is_true { b"TRUE" } else { b"FALSE" });
        let has = |what| answers(game.is_game && game.host.has(what));
        // the field has the words, that can be others than true or false
        let says = |id| match game.is_game {
            true => chosen(&known_upper(fields.get(id))),
            false => answers(false),
        };
        match filter {
            Filter::Genre => {
                let mut ids = genre_ids(fields, genres).into_iter();
                ids.any(|id| chosen(id.to_string().as_bytes()))
            }
            Filter::Family => chosen(&known_upper(fields.get(Id::Family))),
            Filter::Tag => any(&known_upper(fields.get(Id::Tags))),
            Filter::Language => any(&known_upper(fields.get(Id::Language))),
            Filter::Region => any(&known_upper(fields.get(Id::Region))),
            Filter::Rating => chosen(rating(fields)),
            Filter::Year => chosen(match year(fields) {
                b"" => UNKNOWN,
                year => year,
            }),
            Filter::Company => {
                let other = other_company(fields);
                chosen(&known_upper(&company(fields)))
                    || (!other.is_empty() && other != UNKNOWN && chosen(&other))
            }
            Filter::Players => {
                let (min, max) = players(fields.get(Id::Players));
                if min <= 0 {
                    return max > 0 && chosen(max.to_string().as_bytes());
                }
                let mut counts = self.chosen(filter).map(to_integer);
                counts.any(|count| (min..=max).contains(&count))
            }
            Filter::Played => answers(to_integer(fields.get(Id::PlayCount)) != 0),
            Filter::Favorite => says(Id::Favorite),
            Filter::KidGame => says(Id::KidGame),
            Filter::Downloaded => answers(!game.is_game || !game.host.has(Trait::Remote)),
            Filter::Achievements => has(Trait::Achievements),
            Filter::Vertical => has(Trait::Vertical),
            Filter::LightGun => has(Trait::LightGun),
            Filter::Wheel => has(Trait::Wheel),
            Filter::Trackball => has(Trait::Trackball),
            Filter::Spinner => has(Trait::Spinner),
            // yes and no were the only values once: some collections still have them
            Filter::HasMedia => self.chosen(filter).any(|value| match value {
                b"TRUE" => game.host.has(Trait::AnyMedia),
                b"FALSE" => !game.host.has(Trait::AnyMedia),
                key => game.host.has_media(key),
            }),
            Filter::MissingMedia => self.chosen(filter).any(|key| !game.host.has_media(key)),
        }
    }

    /// Reads the element of a dynamic collection. Its systems are added to those it already has.
    pub fn load(&mut self, tree: &Tree, node: u32, genres: Option<&Genres>) {
        self.clear();
        for element in elements(tree, node) {
            let (name, text) = (tree.name(element), tree.text(element));
            if name == b"system" {
                self.systems.insert(text.into());
            } else if name == b"text" {
                self.text = text.into();
            }
            let filter = FILTERS.iter().find(|filter| filter.2.as_bytes() == name);
            let Some((filter, ..)) = filter else {
                continue;
            };
            let value = match filter {
                Filter::Genre => genres
                    .and_then(|genres| genres.find(text))
                    .map(|id| id.to_string().into_bytes()),
                _ => Some(text.into()),
            };
            self.chosen[*filter as usize].extend(value);
        }
        self.is_active = self.chosen.each_ref().map(|chosen| !chosen.is_empty());
    }

    /// `genre_name` gives the name of a genre from its number, or nothing.
    pub fn save(&self, tree: &mut Tree, node: u32, genre_name: impl Fn(&[u8]) -> Vec<u8>) {
        let mut add = |name: &str, value: &[u8]| {
            let element = tree.append(node, name.as_bytes());
            tree.set_text(element, value);
        };
        for system in &self.systems {
            add("system", system);
        }
        if !self.text.is_empty() {
            add("text", &self.text);
        }
        for (filter, _, name) in FILTERS {
            for value in self.chosen(filter) {
                if filter != Filter::Genre {
                    add(name, value);
                    continue;
                }
                let genre = upper(&genre_name(value));
                if !genre.is_empty() {
                    add(name, &genre);
                }
            }
        }
    }
}

/// The summary of the active filters shown in the header of a list: the search, then each active filter with a
/// non-empty list of chosen values, separated by `, `. `decls` are the filter numbers and their localized labels in
/// menu order; `genre_name` translates the value of the genre filter, when the genre is known.
pub fn display_label<'a>(
    filters: &Filters,
    include_text: bool,
    search_label: &[u8],
    decls: impl IntoIterator<Item = (i32, &'a [u8])>,
    mut genre_name: impl FnMut(&[u8]) -> Option<Vec<u8>>,
) -> Vec<u8> {
    let mut info = Vec::new();
    let text = filters.text();
    if include_text && !text.is_empty() {
        info.extend_from_slice(search_label);
        info.extend_from_slice(b" : ");
        info.extend_from_slice(text);
    }

    for (number, menu_label) in decls {
        let Some(filter) = from_number(number) else {
            continue;
        };
        if !filters.is_active(filter) {
            continue;
        }

        let mut items = Vec::new();
        for item in filters.chosen(filter) {
            if item.is_empty() {
                continue;
            }
            let shown = if filter == Filter::Genre {
                genre_name(item)
            } else {
                None
            }
            .unwrap_or_else(|| item.to_vec());
            if !items.is_empty() {
                items.extend_from_slice(b", ");
            }
            items.extend_from_slice(&shown);
        }

        if !items.is_empty() {
            if !info.is_empty() {
                info.extend_from_slice(b", ");
            }
            info.extend_from_slice(menu_label);
            info.extend_from_slice(b" : ");
            info.extend_from_slice(&items);
        }
    }
    info
}

/// Kid mode restricts the list to the kid games unless the user disabled the filters. Each check is only made when
/// the previous one did not decide. Returns whether the filter was set.
pub fn apply_ui_mode_filters(
    filters: &mut Filters,
    force_disable_filters: impl FnOnce() -> bool,
    is_kid: impl FnOnce() -> bool,
) -> bool {
    if force_disable_filters() || !is_kid() {
        return false;
    }
    filters.choose(Filter::KidGame, &[b"TRUE"]);
    filters.set_active(Filter::KidGame, true);
    true
}

fn upper(value: &[u8]) -> Vec<u8> {
    let mut value = value.to_vec();
    let length = crate::case::make_upper(&mut value);
    value.truncate(length);
    value
}

fn known_upper(value: &[u8]) -> Vec<u8> {
    match value {
        b"" => UNKNOWN.into(),
        value => upper(value),
    }
}

/// The genres of a game, each one after the genre it is a part of.
fn genre_ids(game: &Metadata, genres: Option<&Genres>) -> Vec<i32> {
    let mut found = Vec::new();
    let Some(genres) = genres else {
        return found;
    };
    split(game.get(Id::GenreIds), b',', true, |id| {
        if let Some(genre) = genres.get(to_integer(id)) {
            let parent = genres.get(genre.parent_id).filter(|_| genre.parent_id != 0);
            found.extend(parent.map(|parent| parent.id));
            found.push(genre.id);
        }
    });
    found
}

fn company(game: &Metadata) -> Vec<u8> {
    match game.get(Id::Publisher) {
        b"" => upper(game.get(Id::Developer)),
        publisher => upper(publisher),
    }
}

/// The developer, if there is a publisher too.
fn other_company(game: &Metadata) -> Vec<u8> {
    match game.get(Id::Publisher) {
        b"" => Vec::new(),
        _ => upper(game.get(Id::Developer)),
    }
}

/// Empty if it is unknown.
fn year(game: &Metadata) -> &[u8] {
    match game.get(Id::ReleaseDate) {
        date @ [b'1' | b'2', _, _, _, ..] => &date[..4],
        _ => b"",
    }
}

fn rating(game: &Metadata) -> &'static [u8] {
    let rating = to_float(game.get(Id::Rating)).min(1.0);
    if rating <= 0.0 {
        return UNKNOWN;
    }
    match (f64::from(rating * 5.0) + 0.5) as usize {
        0 => b"0 STARS", // not in the menu
        stars => RATINGS[stars - 1].as_bytes(),
    }
}

/// `2`, `1-4` or `2+` players.
pub(crate) fn players(text: &[u8]) -> (i32, i32) {
    if text.is_empty() {
        return (-1, -1);
    }
    let text: Vec<u8> = text.iter().fold(Vec::new(), |mut out, byte| {
        match byte {
            b'+' => out.extend(b"-99999"),
            byte => out.push(*byte),
        }
        out
    });
    match text.iter().rposition(|byte| *byte == b'-') {
        Some(at) => (to_integer(&text[..at]), to_integer(&text[at + 1..])),
        None => (1, to_integer(&text)),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    struct TestHost(Vec<Trait>);

    impl Host for TestHost {
        fn has(&self, what: Trait) -> bool {
            self.0.contains(&what)
        }
        fn has_media(&self, key: &[u8]) -> bool {
            key == b"image"
        }
    }

    fn fields(values: &[(Id, &str)]) -> Metadata {
        let mut game = Metadata::default();
        for (id, value) in values {
            game.set(*id, value.as_bytes(), None, b"");
        }
        game
    }

    fn chosen(filter: Filter, value: &str) -> Filters {
        let mut filters = Filters::default();
        filters.known[filter as usize].insert(value.into(), 1);
        filters.choose(filter, &[value.as_bytes(), b"another"]);
        filters.set_active(filter, true);
        filters
    }

    fn passes(filters: &Filters, game: &Metadata, host: &TestHost) -> bool {
        let game = Game {
            fields: game,
            name: b"Zelda",
            system: b"snes",
            is_game: true,
            host,
        };
        filters.score(&game, None, false) != 0
    }

    #[test]
    fn numbers_are_in_order() {
        assert!(FILTERS.windows(2).all(|pair| pair[0].1 < pair[1].1));
        for (at, filter) in FILTERS.iter().enumerate() {
            assert_eq!(filter.0 as usize, at);
            assert_eq!(from_number(filter.1), Some(filter.0));
        }
        assert_eq!(from_number(0), None);
    }

    #[test]
    fn each_filter() {
        let game = fields(&[
            (Id::Tags, "liked,Slow"),
            (Id::Rating, "0.2"),
            (Id::Players, "2+"),
            (Id::Publisher, "Nintendo"),
            (Id::Developer, "hal"),
            (Id::ReleaseDate, "19940321T000000"),
        ]);
        let host = TestHost(vec![Trait::Wheel, Trait::Remote]);
        for (filter, value, expected) in [
            (Filter::Tag, "SLOW", true),
            (Filter::Tag, "BUGGY", false),
            (Filter::Rating, "1 STAR", true),
            (Filter::Rating, "2 STARS", false),
            (Filter::Players, "5", true),
            (Filter::Players, "4", true),
            (Filter::Players, "1", false),
            (Filter::Company, "NINTENDO", true),
            (Filter::Company, "HAL", true),
            (Filter::Company, "SEGA", false),
            (Filter::Year, "1994", true),
            (Filter::Family, "UNKNOWN", true),
            (Filter::Favorite, "FALSE", true),
            (Filter::Wheel, "TRUE", true),
            (Filter::Spinner, "TRUE", false),
            (Filter::Downloaded, "FALSE", true),
            (Filter::HasMedia, "image", true),
            (Filter::HasMedia, "FALSE", true),
            (Filter::MissingMedia, "image", false),
        ] {
            let filters = chosen(filter, value);
            assert_eq!(passes(&filters, &game, &host), expected, "{filter:?}");
        }
    }

    #[test]
    fn almost_no_star() {
        let (game, host) = (fields(&[(Id::Rating, "0.05")]), TestHost(Vec::new()));
        assert!(!passes(&chosen(Filter::Rating, "1 STAR"), &game, &host));
        assert!(!passes(&chosen(Filter::Rating, "UNKNOWN"), &game, &host));
    }

    #[test]
    fn no_players() {
        let (game, host) = (fields(&[(Id::Players, "0-0")]), TestHost(Vec::new()));
        assert!(!passes(&chosen(Filter::Players, "0"), &game, &host));
    }

    #[test]
    fn known_values() {
        let (game, mut filters) = (fields(&[(Id::Region, "eu,us")]), Filters::default());
        filters.index(&game, None, false);
        filters.index(&game, None, false);
        filters.index(&game, None, true);
        assert!(filters.known(Filter::Region).eq([&b"EU"[..], b"US"]));
        assert!(filters.known(Filter::Language).eq([UNKNOWN]));
        assert_eq!(filters.known(Filter::Players).count(), 9);
        filters.index(&game, None, true);
        assert_eq!(filters.known(Filter::Region).count(), 0);

        filters.reset(&[b"LIKED"], false);
        assert_eq!(filters.known(Filter::Players).count(), 0);
        assert_eq!(filters.known(Filter::Downloaded).count(), 0);
        assert!(filters.known(Filter::Tag).eq([&b"LIKED"[..]]));
    }

    #[test]
    fn dynamic_collection() {
        let mut filters = chosen(Filter::Year, "1994");
        filters.set_text(b"zelda", true);
        filters.choose_system(b"snes", true);
        let mut tree = Tree::default();
        let node = tree.append(0, b"filter");
        filters.save(&mut tree, node, |_| Vec::new());

        let mut loaded = Filters::default();
        loaded.load(&tree, node, None);
        assert_eq!(loaded.text(), b"zelda");
        assert!(loaded.is_active(Filter::Year) && loaded.is_chosen(Filter::Year, b"1994"));
        assert!(loaded.has_system(b"snes") && !loaded.has_system(b"nes"));
        assert!(!loaded.is_by_relevance());

        loaded.copy(&Filters::default());
        assert!(loaded.is_filtered() && loaded.text().is_empty());
        // only limited to its systems: it has all their games
        let (game, host) = (fields(&[]), TestHost(Vec::new()));
        assert!(passes(&loaded, &game, &host));
        loaded.choose_system(b"snes", false);
        loaded.choose_system(b"nes", true);
        assert!(!passes(&loaded, &game, &host));
        loaded.clear_systems();
        assert!(!loaded.is_filtered());
    }

    #[test]
    fn display_label_follows_the_declarations_and_skips_empty_values() {
        let mut filters = Filters::default();
        filters.known[Filter::Tag as usize].insert(b"SLOW".to_vec(), 1);
        filters.known[Filter::Tag as usize].insert(b"LIKED".to_vec(), 1);
        filters.known[Filter::Tag as usize].insert(Vec::new(), 1);
        filters.choose(Filter::Tag, &[b"SLOW", b"", b"LIKED"]);
        filters.set_active(Filter::Tag, true);
        filters.known[Filter::Genre as usize].insert(b"1".to_vec(), 1);
        filters.choose(Filter::Genre, &[b"1"]);
        filters.set_active(Filter::Genre, true);
        filters.set_active(Filter::KidGame, true);
        filters.set_active(Filter::Favorite, true);
        filters.set_text(b"zelda", true);

        let decls: [(i32, &[u8]); 5] = [
            (4, b"TAG"),
            (7, b"KIDGAME"),
            (1, b"GENRE"),
            (12, b"FAVORITES"),
            (99, b"UNKNOWN"),
        ];
        let label = display_label(&filters, true, b"SEARCH", decls, |id| {
            assert_eq!(id, b"1");
            Some(b"Action".to_vec())
        });
        assert_eq!(
            label,
            b"SEARCH : zelda, TAG : LIKED, SLOW, GENRE : Action".as_slice()
        );

        let label = display_label(&filters, false, b"SEARCH", decls, |_| None);
        assert_eq!(label, b"TAG : LIKED, SLOW, GENRE : 1".as_slice());

        filters.choose(Filter::Genre, &[]);
        filters.set_active(Filter::Genre, true);
        let empty = display_label(&filters, true, b"SEARCH", decls, |_| Some(b"x".to_vec()));
        assert_eq!(empty, b"SEARCH : zelda, TAG : LIKED, SLOW".as_slice());
        // unknown filter numbers are ignored, as the old isFilteredBy
        let only_unknown = display_label(
            &filters,
            false,
            b"SEARCH",
            [(99, b"UNKNOWN".as_slice())],
            |_| None,
        );
        assert!(only_unknown.is_empty());
    }

    #[test]
    fn ui_mode_filters_short_circuit_and_activate_kid_game() {
        let mut filters = Filters::default();
        let calls = std::cell::Cell::new(0);
        assert!(!apply_ui_mode_filters(
            &mut filters,
            || {
                calls.set(calls.get() + 1);
                true
            },
            || {
                calls.set(calls.get() + 10);
                true
            }
        ));
        assert_eq!(calls.get(), 1);
        assert!(!filters.is_active(Filter::KidGame));

        assert!(!apply_ui_mode_filters(
            &mut filters,
            || false,
            || {
                calls.set(calls.get() + 10);
                false
            }
        ));
        assert_eq!(calls.get(), 11);
        assert!(!filters.is_active(Filter::KidGame));

        filters.known[Filter::KidGame as usize].insert(b"TRUE".to_vec(), 1);
        filters.known[Filter::KidGame as usize].insert(b"FALSE".to_vec(), 1);
        assert!(apply_ui_mode_filters(&mut filters, || false, || true));
        assert!(filters.is_active(Filter::KidGame));
        assert!(filters.is_chosen(Filter::KidGame, b"TRUE"));
        assert!(!filters.is_chosen(Filter::KidGame, b"FALSE"));
    }
}
