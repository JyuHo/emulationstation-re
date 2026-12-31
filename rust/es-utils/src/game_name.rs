//! The names of the games in the lists, with what the user sorts them by and their icons.

use crate::game_order::Sort;
use crate::metadata::{Id, Metadata};
use crate::numbers::{to_float, to_integer};

const FOLDER: &str = "\u{F07C} ";
const FAVORITE: &str = "\u{F006} ";
const STAR: &str = "\u{F005}";
const VERSIONS: &str = "\u{F0C5}";

/// What is after the name of a game. Each one is a bit of `Game::icons`, in this order.
const ICONS: [&str; 8] = [
    "\u{F05B}", // light gun
    "\u{F1B9}", // wheel
    "\u{F111}", // trackball
    "\u{F10C}", // spinner
    "\u{F091}", // achievements
    "\u{F0C7}", // saves
    "\u{F02D}", // manual
    "\u{F0C2}", // a game of RomM that is not downloaded yet
];

/// The flags of the font, for the languages and regions of `language.rs`.
const FLAGS: [&str; 22] = [
    "au", "br", "ca", "ch", "de", "es", "eu", "fr", "gr", "in", "it", "jp", "kr", "nl", "no", "pt",
    "ru", "sw", "uk", "us", "wr", "pl",
];

/// The icon of a flag, or nothing if there is none.
pub fn flag(language: &[u8]) -> String {
    let place = FLAGS.iter().position(|flag| flag.as_bytes() == language);
    place
        .and_then(|place| char::from_u32(0xF300 + place as u32))
        .map(String::from)
        .unwrap_or_default()
}

/// Where the user wants the flags, or the tags.
#[derive(Clone, Copy, PartialEq)]
pub enum Side {
    Before,
    After,
    Hidden,
}

pub struct Game<'a> {
    pub name: &'a [u8],
    pub fields: &'a Metadata,
    /// Those of the game itself, for one of a collection.
    pub source: &'a Metadata,
    /// The name of its system, if it is shown.
    pub system: Option<&'a [u8]>,
    /// The icon of its flag.
    pub flag: &'a [u8],
    pub flag_side: Side,
    /// The icons of its tags.
    pub tags: &'a [&'a [u8]],
    pub tag_side: Side,
    pub icons: u32,
    pub has_versions: bool,
    pub is_favorite: bool,
    pub is_folder: bool,
    /// Whether a folder has its icon.
    pub has_folder_icon: bool,
}

/// The name of a game in a list with this sort (`FileSorts::SortId`). `unknown` is this word in the language of the user.
pub fn shown(game: &Game, sort: usize, unknown: &[u8]) -> Vec<u8> {
    let sort = Sort::from_number(sort).0;
    let mut name = sorted_by(game, sort, unknown);
    if let Some(system) = game.system {
        name = match sort {
            // Already there
            Sort::YearThenSystem => name,
            Sort::System | Sort::SystemThenYear => before(system, &name),
            _ => [&name, &b" ["[..], system, b"]"].concat(),
        };
    }

    let mut first: Vec<&[u8]> = Vec::new();
    let mut last: Vec<&[u8]> = Vec::new();
    if game.has_versions {
        first.push(VERSIONS.as_bytes());
    }
    match game.tag_side {
        Side::Before => first.extend(game.tags),
        Side::After => last.extend(game.tags),
        Side::Hidden => {}
    }
    let icons = ICONS
        .iter()
        .enumerate()
        .filter(|(i, _)| game.icons & (1 << i) != 0);
    last.extend(icons.map(|(_, icon)| icon.as_bytes()));
    if game.flag_side == Side::After {
        last.push(game.flag);
    }
    if !first.is_empty() {
        name = [&first.join(&b' '), &b" "[..], &name].concat();
    }

    if game.is_folder && !game.is_favorite {
        let icon = if game.has_folder_icon { FOLDER } else { "" };
        return [icon.as_bytes(), &name].concat();
    }
    let flag = if game.flag_side == Side::Before {
        [game.flag, b" "].concat()
    } else {
        Vec::new()
    };
    let favorite = if game.is_favorite { FAVORITE } else { "" };
    [&flag, favorite.as_bytes(), &name, b"  ", &last.join(&b' ')].concat()
}

/// The name with what the list is sorted by.
fn sorted_by(game: &Game, sort: Sort, unknown: &[u8]) -> Vec<u8> {
    let name = game.name;
    let with = |id, default| {
        let value = game.source.get(id);
        before(if value.is_empty() { default } else { value }, name)
    };
    match sort {
        Sort::Genre => with(Id::Genre, unknown),
        Sort::TimesPlayed => with(Id::PlayCount, b"0"),
        Sort::Developer => with(Id::Developer, unknown),
        Sort::Publisher => with(Id::Publisher, unknown),
        Sort::Players => with(Id::Players, b"1"),
        Sort::Rating => {
            let rating = to_float(game.source.get(Id::Rating)).clamp(0.0, 1.0);
            let stars = STAR.repeat((rating * 5.0 + 0.5) as usize);
            [name, b" ", stars.as_bytes()].concat()
        }
        Sort::ReleaseDate | Sort::SystemThenYear | Sort::YearThenSystem => {
            let date = game.fields.get(Id::ReleaseDate);
            let year = to_integer(&date[..date.len().min(4)]);
            let year = if (1000..9999).contains(&year) {
                year.to_string()
            } else {
                "????".to_string()
            };
            match game.system {
                Some(system) if sort == Sort::YearThenSystem => {
                    before(year.as_bytes(), &before(system, name))
                }
                _ => before(year.as_bytes(), name),
            }
        }
        Sort::GameTime => {
            let seconds = to_integer(game.fields.get(Id::GameTime));
            if seconds <= 0 {
                return name.to_vec();
            }
            let (hours, minutes, seconds) = (seconds / 3600, seconds / 60 % 60, seconds % 60);
            let time = if hours > 0 {
                format!(" [{hours:02}:{minutes:02}:{seconds:02}]")
            } else {
                format!(" [{minutes:02}:{seconds:02}]")
            };
            [name, time.as_bytes()].concat()
        }
        _ => name.to_vec(),
    }
}

fn before(value: &[u8], name: &[u8]) -> Vec<u8> {
    [b"[", value, b"] ", name].concat()
}

/// What the settings and the system say of the names of its games, asked only when needed.
pub trait SystemNameProbe {
    fn is_game_system(&self) -> bool;
    fn is_collection(&self) -> bool;
    fn collection_show_system_info(&self) -> bool;
    fn folder_view_mode(&self) -> Vec<u8>;
}

/// Whether a list of a system shows, in the names of its games, the system that each one comes from.
pub fn system_name_shown(probe: &impl SystemNameProbe) -> bool {
    let shown =
        (!probe.is_game_system() || probe.is_collection()) && probe.collection_show_system_info();
    if shown && !probe.is_game_system() && probe.folder_view_mode() != b"never" {
        false
    } else {
        shown
    }
}

/// Whether one entry of a list shows its system in its name.
pub fn entry_shows_system(
    show_system_name: bool,
    is_in_collections: bool,
    system_is_game_system: bool,
) -> bool {
    show_system_name && !is_in_collections && system_is_game_system
}

#[cfg(test)]
mod tests {
    use super::*;

    fn fields(values: &[(Id, &str)]) -> Metadata {
        let mut fields = Metadata::default();
        for (id, value) in values {
            fields.set(*id, value.as_bytes(), None, b"/home");
        }
        fields
    }

    fn game(fields: &Metadata) -> Game<'_> {
        Game {
            name: b"Zelda",
            fields,
            source: fields,
            system: None,
            flag: b"F",
            flag_side: Side::Hidden,
            tags: &[],
            tag_side: Side::Hidden,
            icons: 0,
            has_versions: false,
            is_favorite: false,
            is_folder: false,
            has_folder_icon: true,
        }
    }

    fn text(game: &Game, sort: usize) -> String {
        String::from_utf8(shown(game, sort, b"Unknown")).unwrap()
    }

    #[test]
    fn sorts() {
        let known = fields(&[
            (Id::Genre, "RPG"),
            (Id::Rating, "0.7"),
            (Id::ReleaseDate, "19911121T000000"),
            (Id::GameTime, "109805"),
        ]);
        let game = Game {
            system: Some(b"SNES"),
            ..game(&known)
        };
        assert_eq!(text(&game, 0), "Zelda [SNES]  ");
        assert_eq!(
            (text(&game, 12), text(&game, 14)),
            (
                "[RPG] Zelda [SNES]  ".into(),
                "[Unknown] Zelda [SNES]  ".into()
            )
        );
        assert_eq!(
            text(&game, 2),
            "Zelda \u{F005}\u{F005}\u{F005}\u{F005} [SNES]  "
        );
        assert_eq!(
            (text(&game, 10), text(&game, 11)),
            (
                "[1991] Zelda [SNES]  ".into(),
                "[1991] Zelda [SNES]  ".into()
            )
        );
        assert_eq!(
            (text(&game, 24), text(&game, 26)),
            (
                "[SNES] [1991] Zelda  ".into(),
                "[1991] [SNES] Zelda  ".into()
            )
        );
        assert_eq!(text(&game, 23), "Zelda [30:30:05] [SNES]  ");
    }

    #[test]
    fn nothing_known() {
        let nothing = fields(&[(Id::GameTime, "65")]);
        let game = game(&nothing);
        assert_eq!(
            (text(&game, 4), text(&game, 8), text(&game, 10)),
            (
                "[0] Zelda  ".into(),
                "[1] Zelda  ".into(),
                "[????] Zelda  ".into()
            )
        );
        assert_eq!(
            (text(&game, 2), text(&game, 22)),
            ("Zelda   ".into(), "Zelda [01:05]  ".into())
        );
    }

    #[test]
    fn icons() {
        let nothing = fields(&[]);
        let all = Game {
            flag_side: Side::Before,
            tags: &[b"T", b"U"],
            tag_side: Side::Before,
            icons: 1 | (1 << 7),
            has_versions: true,
            is_favorite: true,
            ..game(&nothing)
        };
        assert_eq!(
            text(&all, 0),
            "F \u{F006} \u{F0C5} T U Zelda  \u{F05B} \u{F0C2}"
        );
        let after = Game {
            flag_side: Side::After,
            tag_side: Side::After,
            is_favorite: false,
            has_versions: false,
            ..all
        };
        assert_eq!(text(&after, 0), "Zelda  T U \u{F05B} \u{F0C2} F");
        let folder = Game {
            is_folder: true,
            ..after
        };
        assert_eq!(
            (
                text(&folder, 0),
                text(
                    &Game {
                        has_folder_icon: false,
                        ..folder
                    },
                    0
                )
            ),
            ("\u{F07C} Zelda".into(), "Zelda".into())
        );
        assert_eq!(
            (flag(b"au"), flag(b"pl"), flag(b"xx")),
            ("\u{F300}".into(), "\u{F315}".into(), String::new())
        );
    }

    struct NameSystem {
        game: bool,
        collection: bool,
        info: bool,
        mode: &'static str,
        calls: std::cell::RefCell<Vec<&'static str>>,
    }

    impl SystemNameProbe for NameSystem {
        fn is_game_system(&self) -> bool {
            self.calls.borrow_mut().push("game");
            self.game
        }
        fn is_collection(&self) -> bool {
            self.calls.borrow_mut().push("collection");
            self.collection
        }
        fn collection_show_system_info(&self) -> bool {
            self.calls.borrow_mut().push("info");
            self.info
        }
        fn folder_view_mode(&self) -> Vec<u8> {
            self.calls.borrow_mut().push("mode");
            self.mode.as_bytes().to_vec()
        }
    }

    #[test]
    fn system_names_in_the_lists() {
        let shown = |game, collection, info, mode: &'static str| {
            let probe = NameSystem {
                game,
                collection,
                info,
                mode,
                calls: std::cell::RefCell::new(Vec::new()),
            };
            system_name_shown(&probe)
        };
        assert!(!shown(true, false, true, "never"));
        assert!(shown(true, true, true, "never"));
        assert!(shown(false, false, true, "never"));
        assert!(!shown(false, false, true, "always"));
        assert!(!shown(false, false, true, "auto"));
        assert!(!shown(false, false, false, "never"));
        let lazy = |game, collection, info, mode: &'static str| {
            let probe = NameSystem {
                game,
                collection,
                info,
                mode,
                calls: std::cell::RefCell::new(Vec::new()),
            };
            let shown = system_name_shown(&probe);
            (shown, probe.calls.into_inner())
        };
        assert_eq!(
            lazy(true, false, true, "always"),
            (false, vec!["game", "collection"])
        );
        assert_eq!(
            lazy(true, true, false, "always"),
            (false, vec!["game", "collection", "info"])
        );
        assert_eq!(
            lazy(false, false, true, "never"),
            (true, vec!["game", "info", "game", "mode"])
        );
        assert_eq!(
            lazy(false, false, true, "always"),
            (false, vec!["game", "info", "game", "mode"])
        );
        assert_eq!(
            (
                entry_shows_system(true, false, true),
                entry_shows_system(true, true, true),
                entry_shows_system(true, false, false),
                entry_shows_system(false, false, true)
            ),
            (true, false, false, false)
        );
    }
}
