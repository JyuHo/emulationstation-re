//! The collections: the games of the automatic ones, the names of those of the user, and their descriptions.

use crate::case::lower;
use crate::compare::compare_ignore_case;
use crate::game_filters::{players, Trait};
use crate::genre::Genres;
use crate::metadata::{Id, Metadata};
use crate::numbers::to_integer;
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

/// The largest number of games kept in the "last played" collection.
pub const LAST_PLAYED_MAX: i32 = 50;

/// The new value of the favorite flag of a game when it is toggled.
pub fn toggled_favorite(current: &[u8]) -> bool {
    current != b"true"
}

/// Whether a collection is the special "favorites" one, without regard to case.
pub fn is_favorites(name: &[u8]) -> bool {
    compare_ignore_case(name, b"favorites") == 0
}

/// The text of the description of a collection: the first names, one per line.
pub fn games_list(names: &[&[u8]]) -> Vec<u8> {
    let mut text = vec![b'\n'];
    for (place, name) in names.iter().take(4).enumerate() {
        text.extend_from_slice(if place == 0 { b"- " } else { b"\n- " });
        text.extend_from_slice(name);
    }
    text
}

/// Whether the collection shown in an options page can be deleted: not the bundle that lists them all.
pub fn can_delete_collection(name: &[u8], bundle_name: &[u8]) -> bool {
    name != bundle_name
}

/// Whether the genre can have an automatic collection of its own.
pub fn genre_decl(parent_id: i32, genre_id: i32) -> bool {
    parent_id == 0 && !matches!(genre_id, 32..=35)
}

/// The collection that an options page edits: the system itself, or the item chosen in the collections bundle.
pub fn custom_collection_name(
    editing_system: &[u8],
    bundle_name: &[u8],
    cursor_is_folder: bool,
    cursor_name: &[u8],
    cursor_system_name: &[u8],
) -> Vec<u8> {
    if editing_system != bundle_name {
        return editing_system.to_vec();
    }
    if cursor_is_folder {
        cursor_name.to_vec()
    } else {
        cursor_system_name.to_vec()
    }
}

/// The type, name and theme folder of a collection of a genre or of an arcade system.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Declaration {
    pub kind: i32,
    pub name: Vec<u8>,
    pub theme_folder: Vec<u8>,
}

/// The declaration of the collection of a genre: type `10000 + id`, name `_<short>`, theme folder `auto-<short>`.
pub fn genre_declaration(id: i32, short_name: &[u8]) -> Declaration {
    Declaration {
        kind: 10_000i32.wrapping_add(id),
        name: [&b"_"[..], short_name].concat(),
        theme_folder: [&b"auto-"[..], short_name].concat(),
    }
}

/// The declaration of the collection of an arcade system: type `1000 + number`, name `z<short>`, theme folder
/// `<short>`.
pub fn arcade_declaration(number: u16, short_name: &[u8]) -> Declaration {
    Declaration {
        kind: 1_000i32.wrapping_add(i32::from(number)),
        name: [&b"z"[..], short_name].concat(),
        theme_folder: short_name.to_vec(),
    }
}

/// The description of a non-empty collection: the translated template with the number of games and their list,
/// cut at 1023 bytes like `snprintf` in a buffer of 1024 bytes.
pub fn description(template: &[u8], count: i32, games_list: &[u8]) -> Vec<u8> {
    let number = count.to_string();
    let mut out = Vec::with_capacity(template.len() + games_list.len() + number.len());
    let mut at = 0;
    while at < template.len() {
        if template[at] == b'%' && at + 1 < template.len() {
            match template[at + 1] {
                b'%' => {
                    out.push(b'%');
                    at += 2;
                    continue;
                }
                b'i' | b'd' => {
                    out.extend_from_slice(number.as_bytes());
                    at += 2;
                    continue;
                }
                b's' => {
                    out.extend_from_slice(games_list);
                    at += 2;
                    continue;
                }
                _ => {}
            }
        }
        out.push(template[at]);
        at += 1;
    }
    out.truncate(1023);
    out
}

/// The number of games to keep when a collection is limited to `limit`.
pub fn kept_games(size: usize, limit: i32) -> usize {
    let limit = usize::try_from(limit).unwrap_or(0);
    size.min(limit)
}

/// A comma list with `name` added at its end, or only `name` if it was empty.
pub fn appended(shown: &[u8], name: &[u8]) -> Vec<u8> {
    if shown.is_empty() {
        name.to_vec()
    } else {
        [shown, b",", name].concat()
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
    fn enabled_settings() {
        assert!(is_enabled(b"favorites,recent", b"favorites"));
        assert!(is_enabled(b"favorites,recent", b"recent"));
        assert!(!is_enabled(b"favorites,recent", b"all"));
        assert!(!is_enabled(b"favorites,recent", b"Favorites"));
        assert!(!is_enabled(b"", b"favorites"));
        assert!(is_enabled(b",,mine,", b"mine"));
    }
    #[test]
    fn favorites_and_lists() {
        assert!(toggled_favorite(b""));
        assert!(toggled_favorite(b"false"));
        assert!(!toggled_favorite(b"true"));
        assert!(is_favorites(b"Favorites"));
        assert!(!is_favorites(b"favorite"));
        assert_eq!(
            games_list(&[b"One", b"Two", b"Three", b"Four", b"Five"]),
            b"\n- One\n- Two\n- Three\n- Four"
        );
        assert_eq!(games_list(&[]), b"\n");
        assert_eq!(kept_games(10, LAST_PLAYED_MAX), 10);
        assert_eq!(kept_games(51, LAST_PLAYED_MAX), 50);
        assert!(genre_decl(0, 1) && !genre_decl(1, 1) && !genre_decl(0, 32));
    }

    #[test]
    fn a_collection_is_added_to_the_shown_list() {
        assert_eq!(appended(b"", b"RPG"), b"RPG");
        assert_eq!(appended(b"RPG", b"Shmups"), b"RPG,Shmups");
    }

    #[test]
    fn declarations_and_descriptions() {
        let genre = genre_declaration(7, b"platform");
        assert_eq!(genre.kind, 10007);
        assert_eq!(genre.name, b"_platform");
        assert_eq!(genre.theme_folder, b"auto-platform");
        let arcade = arcade_declaration(75, b"cps1");
        assert_eq!(arcade.kind, 1075);
        assert_eq!(arcade.name, b"zcps1");
        assert_eq!(arcade.theme_folder, b"cps1");

        assert_eq!(
            description(
                b"This collection contains %i games, including: %s",
                3,
                b"\n- A\n- B"
            ),
            b"This collection contains 3 games, including: \n- A\n- B"
        );
        assert_eq!(description(b"%s %% %d", 1, b"x"), b"x % 1");
        let long = vec![b'x'; 1100];
        assert_eq!(description(&long, 0, b"").len(), 1023);
    }
}

#[cfg(test)]
mod custom_name_tests {
    use super::*;

    #[test]
    fn the_bundle_cannot_be_deleted() {
        assert!(!can_delete_collection(b"collections", b"collections"));
        assert!(can_delete_collection(b"RPG", b"collections"));
        assert!(can_delete_collection(b"", b"collections"));
    }

    #[test]
    fn the_bundle_edits_the_chosen_collection() {
        assert_eq!(
            custom_collection_name(b"nes", b"collections", true, b"RPG", b"nes"),
            b"nes"
        );
        assert_eq!(
            custom_collection_name(b"collections", b"collections", true, b"RPG", b"nes"),
            b"RPG"
        );
        assert_eq!(
            custom_collection_name(b"collections", b"collections", false, b"My Game", b"RPG"),
            b"RPG"
        );
        assert_eq!(
            custom_collection_name(b"", b"collections", false, b"x", b"y"),
            b""
        );
    }
}
