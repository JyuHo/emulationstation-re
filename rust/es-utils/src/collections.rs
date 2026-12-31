//! The collections: the games of the automatic ones, the names of those of the user, and their descriptions.

use crate::case::lower;
use crate::game_filters::{players, Trait};
use crate::genre::Genres;
use crate::metadata::{Id, Metadata};
use crate::numbers::to_integer;
use crate::path::generic;
use crate::text::{replace, split, trim};

/// The automatic collections, in the order of `CollectionSystemType`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    AllGames,
    LastPlayed,
    Favorites,
    TwoPlayers,
    FourPlayers,
    NeverPlayed,
    Arcade,
    Achievements,
    Vertical,
    LightGun,
    Wheel,
    Trackball,
    Spinner,
    /// The games of one arcade system.
    ArcadeSystem,
    Genre(i32),
    /// Those of the user.
    Other,
}

impl Kind {
    pub fn from_number(number: i32) -> Self {
        match number {
            0 => Kind::AllGames,
            1 => Kind::LastPlayed,
            2 => Kind::Favorites,
            3 => Kind::TwoPlayers,
            4 => Kind::FourPlayers,
            5 => Kind::NeverPlayed,
            6 => Kind::Arcade,
            7 => Kind::Achievements,
            8 => Kind::Vertical,
            9 => Kind::LightGun,
            10 => Kind::Wheel,
            11 => Kind::Trackball,
            12 => Kind::Spinner,
            1000..10000 => Kind::ArcadeSystem,
            10000..20000 => Kind::Genre(number - 10000),
            _ => Kind::Other,
        }
    }
}

/// Whether an automatic collection has a game. `arcade_system` is the one that the collection shows, and `is_arcade`
/// tells if the system of the game is an arcade one.
pub fn has(
    kind: Kind,
    arcade_system: &[u8],
    game: &Metadata,
    is_arcade: bool,
    genres: Option<&Genres>,
    has_trait: impl Fn(Trait) -> bool,
) -> bool {
    // as texts, like the lists of games always had them
    let is_played = || game.get(Id::PlayCount) > &b"0"[..];
    let can_have = |count: i32| match players(game.get(Id::Players)) {
        (min, max) if min <= 0 => max == count,
        (min, max) => (min..=max).contains(&count),
    };
    match kind {
        Kind::AllGames | Kind::Other => true,
        Kind::LastPlayed => is_played(),
        Kind::NeverPlayed => !is_played(),
        Kind::Favorites => game.get(Id::Favorite) == b"true",
        Kind::TwoPlayers => can_have(2),
        Kind::FourPlayers => can_have(4),
        Kind::Arcade => is_arcade,
        Kind::Achievements => has_trait(Trait::Achievements),
        Kind::Vertical => has_trait(Trait::Vertical),
        Kind::LightGun => has_trait(Trait::LightGun),
        Kind::Wheel => has_trait(Trait::Wheel),
        Kind::Trackball => has_trait(Trait::Trackball),
        Kind::Spinner => has_trait(Trait::Spinner),
        Kind::ArcadeSystem => is_arcade && game.get(Id::ArcadeSystemName) == arcade_system,
        Kind::Genre(id) => has_genre(game, id, genres),
    }
}

/// Also when the game has a part of the genre.
fn has_genre(game: &Metadata, wanted: i32, genres: Option<&Genres>) -> bool {
    let Some(genres) = genres else {
        return false;
    };
    let mut found = false;
    split(game.get(Id::GenreIds), b',', true, |id| {
        if let Some(genre) = genres.get(to_integer(id)) {
            let has_parent = genre.parent_id != 0 && genre.parent_id == wanted;
            found |= genre.id == wanted || has_parent && genres.get(wanted).is_some();
        }
    });
    found
}

/// The name of the collection of a genre: the one of its folder in the themes, after `auto-`.
pub fn genre_name(name: &[u8]) -> Vec<u8> {
    let mut name = lower(name);
    for word in [" ", "'", ",", "-", "game"] {
        let mut out = Vec::new();
        replace(&name, word.as_bytes(), b"", |part| out.extend(part));
        name = out;
    }
    name
}

/// A name for a new collection that is close to the wanted one, that can be the one of a file, and that is free.
pub fn new_name(wanted: &[u8], is_used: impl Fn(&[u8]) -> bool) -> Vec<u8> {
    let is_allowed = |byte: &u8| byte.is_ascii_alphanumeric() || b"-[]() ".contains(byte);
    let mut name: Vec<u8> = wanted.iter().copied().filter(is_allowed).collect();
    if name.is_empty() {
        name = b"New Collection".into();
    }
    let mut free = name.clone();
    let mut count = 0;
    while is_used(&free) {
        count += 1;
        free = [&name, format!(" ({count})").as_bytes()].concat();
    }
    free
}

/// The name of a collection of the user, from the one of its file.
pub fn name_of_file(file: &[u8]) -> Option<&[u8]> {
    let list = file.strip_prefix(b"custom-");
    let list = list.and_then(|name| name.strip_suffix(b".cfg"));
    match list.filter(|name| !name.is_empty()) {
        Some(name) => Some(name),
        None if crate::path::extension(file, true) == b".xcc" => Some(crate::path::stem(file)),
        None => None,
    }
}

/// The paths of the games in the file of a collection, as they are written.
pub fn games(file: &[u8]) -> impl Iterator<Item = &[u8]> {
    let lines = file.split(|byte| *byte == b'\n');
    let lines = lines.filter(|line| !matches!(line, [] | [b'0' | b'#', ..]));
    lines.map(trim)
}

/// The folder of the collections of the user, from the data folder of ES.
pub fn collections_folder(data: &[u8]) -> Vec<u8> {
    generic(&[data, b"/collections"].concat()).into_owned()
}

/// The file of a dynamic collection: `<folder>/<name>.xcc`.
pub fn filtered_collection_path(data: &[u8], name: &[u8]) -> Vec<u8> {
    let folder = collections_folder(data);
    [&folder[..], b"/", name, b".xcc"].concat()
}

/// The file of the settings of a custom collection: `<folder>/custom-<name>.cfg`.
pub fn custom_collection_config_path(data: &[u8], name: &[u8]) -> Vec<u8> {
    let folder = collections_folder(data);
    [&folder[..], b"/custom-", name, b".cfg"].concat()
}

/// Whether a setting like `a,b,c` lists this collection (`CollectionSystemsAuto` and `CollectionSystemsCustom`).
pub fn is_enabled(setting: &[u8], name: &[u8]) -> bool {
    let mut is_listed = false;
    split(setting, b',', true, |item| is_listed |= item == name);
    is_listed
}

/// What a list shows of a collection, from its first games.
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Summary {
    pub rating: Vec<u8>,
    pub players: Vec<u8>,
    pub release_date: Vec<u8>,
    pub developer: Vec<u8>,
    pub genre: Vec<u8>,
}

/// How many games the summary looks at.
pub const SUMMARY_COUNT: usize = 4;

impl Summary {
    /// `none` and `various` are in the language of the user.
    pub fn new<'a>(
        games: impl IntoIterator<Item = &'a Metadata>,
        none: &[u8],
        various: &[u8],
    ) -> Self {
        let mut summary = Summary {
            rating: b"0".into(),
            players: b"1".into(),
            release_date: b"N/A".into(),
            developer: none.into(),
            genre: none.into(),
        };
        let common = |known: &mut Vec<u8>, new: &[u8]| {
            if *known == none || *known == new {
                *known = new.into();
            } else {
                *known = various.into();
            }
        };
        for game in games.into_iter().take(SUMMARY_COUNT) {
            let greatest = |known: &mut Vec<u8>, new: &[u8]| {
                if new > &known[..] {
                    *known = new.into();
                }
            };
            greatest(&mut summary.rating, game.get(Id::Rating));
            greatest(&mut summary.players, game.get(Id::Players));
            let date = game.get(Id::ReleaseDate);
            if !date.is_empty() && date < &summary.release_date[..] {
                summary.release_date = date.into();
            }
            common(&mut summary.developer, game.get(Id::Developer));
            common(&mut summary.genre, game.get(Id::Genre));
        }
        summary
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn game(values: &[(Id, &str)]) -> Metadata {
        let mut game = Metadata::default();
        for (id, value) in values {
            game.set(*id, value.as_bytes(), None, b"");
        }
        game
    }

    #[test]
    fn games_of_each_collection() {
        let game = game(&[
            (Id::PlayCount, "3"),
            (Id::Players, "1-2"),
            (Id::ArcadeSystemName, "cps1"),
        ]);
        let has = |number, is_arcade| {
            let kind = Kind::from_number(number);
            has(kind, b"cps1", &game, is_arcade, None, |what| {
                what == Trait::Wheel
            })
        };
        let found: Vec<i32> = (0..14).filter(|number| has(*number, false)).collect();
        assert_eq!(found, [0, 1, 3, 10, 13]);
        assert!(has(6, true) && has(1005, true) && !has(1005, false));
        assert!(!has(10001, true));
    }

    #[test]
    fn names() {
        let used = |names: &'static [&str]| {
            move |name: &[u8]| names.iter().any(|used| used.as_bytes() == name)
        };
        assert_eq!(new_name(b"My/Games", used(&[])), b"MyGames");
        assert_eq!(new_name("é".as_bytes(), used(&[])), b"New Collection");
        assert_eq!(new_name(b"A", used(&["A", "A (1)"])), b"A (2)");
        let many = |name: &[u8]| name != b"A (12)";
        assert_eq!(new_name(b"A", many), b"A (12)");

        assert_eq!(name_of_file(b"custom-Mine.cfg"), Some(&b"Mine"[..]));
        assert_eq!(name_of_file(b"Dynamic.xcc"), Some(&b"Dynamic"[..]));
        assert_eq!(name_of_file(b"custom-.cfg"), None);
        assert_eq!(name_of_file(b"notes.txt"), None);
        assert_eq!(genre_name(b"Beat'em Up, Board-game"), b"beatemupboard");
    }

    #[test]
    fn file_of_a_collection() {
        let file = b"# games\n./snes/a.zip\r\n\n0\n  ./nes/b.zip";
        assert!(games(file).eq([&b"./snes/a.zip"[..], b"./nes/b.zip"]));
    }

    #[test]
    fn summary() {
        let games = [
            game(&[
                (Id::Rating, "0.5"),
                (Id::Developer, "Sega"),
                (Id::ReleaseDate, "1994"),
            ]),
            game(&[(Id::Rating, "0.7"), (Id::Developer, "Sega")]),
            game(&[(Id::Developer, "Sega"), (Id::Genre, "Action")]),
        ];
        let found = Summary::new(&games, b"None", b"Various");
        assert_eq!(found.rating, b"0.7");
        assert_eq!(found.players, b"1");
        assert_eq!(found.release_date, b"1994");
        assert_eq!(found.developer, b"Sega");
        assert_eq!(found.genre, b"Various");
        assert_eq!(Summary::new(&[], b"None", b"").genre, b"None");
    }

    #[test]
    fn paths_and_enabled_settings() {
        assert_eq!(
            collections_folder(b"/home/me/.emulationstation"),
            b"/home/me/.emulationstation/collections"
        );
        assert_eq!(collections_folder(b"/data\\es"), b"/data/es/collections");
        assert_eq!(
            filtered_collection_path(b"/data", b"Mine"),
            b"/data/collections/Mine.xcc"
        );
        assert_eq!(
            custom_collection_config_path(b"/data", b"Mine"),
            b"/data/collections/custom-Mine.cfg"
        );
        assert!(is_enabled(b"favorites,recent", b"favorites"));
        assert!(is_enabled(b"favorites,recent", b"recent"));
        assert!(!is_enabled(b"favorites,recent", b"all"));
        assert!(!is_enabled(b"favorites,recent", b"Favorites"));
        assert!(!is_enabled(b"", b"favorites"));
        assert!(is_enabled(b",,mine,", b"mine"));
    }
}
