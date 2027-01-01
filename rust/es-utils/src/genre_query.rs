//! The queries over the genres of `Genres.cpp`, `GenresQuery.cpp` and `GameGenre.cpp`: the links between genres and
//! their parents, the filter names of a game, the readable name of a list of ids, and finding a genre by its name.
//! The host keeps the `GameGenre` objects and their map.

use crate::genre::{self, Genres};
use crate::{numbers, text};
use std::sync::OnceLock;

/// What the queries need from the loaded genres. A handle is the one of the host: a `GameGenre*` or whatever it uses.
pub trait Host {
    type Genre: Copy + Eq;
    type Game: Copy + Eq;

    /// `MetaDataList::get(MetaDataId::GenreIds)` of the game.
    fn genre_ids(&self, game: Self::Game) -> Vec<u8>;
    /// The genre with this id in the map, or nothing.
    fn find_genre(&self, id: i32) -> Option<Self::Genre>;
    fn genre_id(&self, genre: Self::Genre) -> i32;
    /// The parent that the linkage gave it, or nothing.
    fn parent(&self, genre: Self::Genre) -> Option<Self::Genre>;
    /// Its names in English, French, German, Spanish, Portuguese and Japanese.
    fn names(&self, genre: Self::Genre) -> [Vec<u8>; 6];
}

/// A parent link to give to the objects of the host: the child, its parent, and whether the parent takes it in its
/// `children`. Only the parent whose own `parentId` is 0 takes children, as in `Genres::init`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Link {
    pub child: usize,
    pub parent: usize,
    pub add_child: bool,
}

/// The links that `Genres::init` gives the genres of the file. The parent is the last genre of the file with its id,
/// as the `std::map` of the old code gave the last pointer for a repeated id. A genre whose parent is unknown, or
/// whose `parentId` is 0, has no link.
pub fn links(list: &[genre::Genre]) -> Vec<Link> {
    let mut last = std::collections::HashMap::new();
    for (place, item) in list.iter().enumerate() {
        last.insert(item.id, place);
    }
    let mut links = Vec::new();
    for (child, item) in list.iter().enumerate() {
        if item.parent_id == 0 {
            continue;
        }
        let Some(&parent) = last.get(&item.parent_id) else {
            continue;
        };
        links.push(Link {
            child,
            parent,
            add_child: list[parent].parent_id == 0,
        });
    }
    links
}

/// `Genres::getGenreFiltersNames`: the id of each genre of the game, with the id of its parent before it when it has
/// one. The ids are separated by commas; an empty part is left out, and what is not a number is 0.
pub fn filters_names<H: Host>(host: &H, game: H::Game) -> Vec<Vec<u8>> {
    let ids = host.genre_ids(game);
    let mut out = Vec::new();
    text::split(&ids, b',', true, |id| {
        if let Some(genre) = host.find_genre(numbers::to_integer(id)) {
            if let Some(parent) = host.parent(genre) {
                out.push(host.genre_id(parent).to_string().into_bytes());
            }
            out.push(host.genre_id(genre).to_string().into_bytes());
        }
    });
    out
}

/// `Genres::genreExists(int)`: only a positive id can be a genre. The lookup is not called for the others.
pub fn exists<H: Host>(host: &H, id: i32) -> bool {
    id > 0 && host.find_genre(id).is_some()
}

/// `Genres::genreExists(MetaDataList*, int)`: whether the filter names of the game hold the id, compared as text.
pub fn exists_for_game<H: Host>(host: &H, game: H::Game, id: i32) -> bool {
    let wanted = id.to_string();
    filters_names(host, game)
        .iter()
        .any(|found| *found == wanted.as_bytes())
}

/// `Utils::String::join`: the separator is added only when what is already there is not empty.
fn join(items: &[Vec<u8>], separator: &[u8]) -> Vec<u8> {
    let mut data = Vec::new();
    for line in items {
        if !data.is_empty() {
            data.extend_from_slice(separator);
        }
        data.extend_from_slice(line);
    }
    data
}

/// `Genres::genreStringFromIds`: the readable names of the known ids, joined by `, `. A genre with a parent is
/// written `Parent / Child`. `localized` takes the language of `locale()`, which is only called when a genre is
/// actually shown and localized, as the static cache of `getLocalizedName` did.
pub fn string_from_ids<H: Host>(
    host: &H,
    ids: &[&[u8]],
    localized: bool,
    mut locale: impl FnMut() -> usize,
) -> Vec<u8> {
    let mut ret: Vec<Vec<u8>> = Vec::new();
    let mut chosen: Option<usize> = None;
    let mut name = |genre: H::Genre, localize: bool| -> Vec<u8> {
        let names = host.names(genre);
        if !localize {
            return names[0].clone();
        }
        let index = match chosen {
            Some(index) => index,
            None => {
                let index = locale();
                chosen = Some(index);
                index
            }
        };
        let slices = names.each_ref().map(Vec::as_slice);
        names[genre::pick(index, &slices)].clone()
    };
    for id in ids {
        if let Some(genre) = host.find_genre(numbers::to_integer(id)) {
            if let Some(parent) = host.parent(genre) {
                let parent_name = name(parent, localized);
                let genre_name = name(genre, localized);
                ret.push([parent_name, b" / ".to_vec(), genre_name].concat());
            } else {
                ret.push(name(genre, localized));
            }
        }
    }
    join(&ret, b", ")
}

/// `Genres::fromGenreName`: the genre whose name the parsed genres know, or whose id is 0 when the parsed genres
/// are missing or do not know it. The map is asked even for id 0, as the old `mGenres.find(es_genres_find(...))`.
pub fn from_name<H: Host>(genres: Option<&Genres>, host: &H, name: &[u8]) -> Option<H::Genre> {
    let id = genres.and_then(|genres| genres.find(name)).unwrap_or(0);
    host.find_genre(id)
}

/// The locale of the genre names, found once as the static `locale` of `GameGenre::getLocalizedName` was.
pub struct LocaleCache(OnceLock<usize>);

impl LocaleCache {
    pub const fn new() -> Self {
        LocaleCache(OnceLock::new())
    }

    /// The locale of `language`, which is only read the first time.
    pub fn get(&self, language: impl FnOnce() -> Vec<u8>) -> usize {
        *self.0.get_or_init(|| genre::locale(&language()))
    }
}

impl Default for LocaleCache {
    fn default() -> Self {
        Self::new()
    }
}

/// The index of the name to show among the six names, as `genre::pick`.
pub fn localized_index(locale: usize, names: &[&[u8]; 6]) -> usize {
    genre::pick(locale, names)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::cell::{Cell, RefCell};

    fn genres_from_xml(xml: &str) -> Genres {
        let file = std::env::temp_dir().join(format!(
            "es-genre-query-{}-{}",
            std::process::id(),
            xml.len()
        ));
        std::fs::write(&file, xml).unwrap();
        let genres = Genres::read(&file).unwrap();
        std::fs::remove_file(&file).unwrap();
        genres
    }

    #[test]
    fn parent_links_follow_the_map_of_the_old_code() {
        let genres = genres_from_xml(
            "<genres>
              <genre><id>1</id><nom_en>Root</nom_en></genre>
              <genre><id>2</id><nom_en>Child</nom_en><parent>1</parent></genre>
              <genre><id>3</id><nom_en>Grand</nom_en><parent>2</parent></genre>
              <genre><id>1</id><nom_en>Root2</nom_en></genre>
              <genre><id>4</id><nom_en>Self</nom_en><parent>4</parent></genre>
              <genre><id>5</id><nom_en>Missing</nom_en><parent>99</parent></genre>
              <genre><id>6</id><nom_en>Late</nom_en><parent>1</parent></genre>
              <genre><nom_en>No id</nom_en></genre>
            </genres>",
        );
        assert_eq!(genres.list.len(), 7);
        let found = links(&genres.list);
        // The second genre 1 is the parent in the map. Grand links to 2, which is not a root, so it is not taken as
        // a child. Self links to itself without taking a child. Missing has no parent.
        assert_eq!(
            found,
            [
                Link {
                    child: 1,
                    parent: 3,
                    add_child: true
                },
                Link {
                    child: 2,
                    parent: 1,
                    add_child: false
                },
                Link {
                    child: 4,
                    parent: 4,
                    add_child: false
                },
                Link {
                    child: 6,
                    parent: 3,
                    add_child: true
                }
            ]
        );
    }

    #[derive(Default)]
    struct Mock {
        genres: RefCell<Vec<MockGenre>>,
        lookup: RefCell<std::collections::HashMap<i32, usize>>,
        game_ids: RefCell<Vec<u8>>,
        lookups: Cell<usize>,
    }

    struct MockGenre {
        id: i32,
        parent: Option<usize>,
        names: [Vec<u8>; 6],
    }

    impl Host for Mock {
        type Genre = usize;
        type Game = ();

        fn genre_ids(&self, _: ()) -> Vec<u8> {
            self.game_ids.borrow().clone()
        }

        fn find_genre(&self, id: i32) -> Option<usize> {
            self.lookups.set(self.lookups.get() + 1);
            self.lookup.borrow().get(&id).copied()
        }

        fn genre_id(&self, genre: usize) -> i32 {
            self.genres.borrow()[genre].id
        }

        fn parent(&self, genre: usize) -> Option<usize> {
            self.genres.borrow()[genre].parent
        }

        fn names(&self, genre: usize) -> [Vec<u8>; 6] {
            self.genres.borrow()[genre].names.clone()
        }
    }

    fn mock() -> Mock {
        let names = |values: [&str; 6]| values.map(|value| value.as_bytes().to_vec());
        let genres = vec![
            MockGenre {
                id: 1,
                parent: None,
                names: names(["Action", "Action", "", "Acción", "Ação", "アクション"]),
            },
            MockGenre {
                id: 2,
                parent: Some(0),
                names: names(["Race", "Course", "", "", "", ""]),
            },
            MockGenre {
                id: 3,
                parent: Some(0),
                names: names(["Empty", "", "", "", "", ""]),
            },
            MockGenre {
                id: 4,
                parent: None,
                names: names(["", "", "", "", "", ""]),
            },
        ];
        let mut lookup = std::collections::HashMap::new();
        for (place, genre) in genres.iter().enumerate() {
            lookup.insert(genre.id, place);
        }
        Mock {
            genres: RefCell::new(genres),
            lookup: RefCell::new(lookup),
            game_ids: RefCell::new(Vec::new()),
            lookups: Cell::new(0),
        }
    }

    #[test]
    fn filter_names_and_existence() {
        let mock = mock();
        *mock.game_ids.borrow_mut() = b"2, 1,x,99,3,2,, -1".to_vec();
        let names = filters_names(&mock, ());
        assert_eq!(
            names
                .iter()
                .map(|name| String::from_utf8(name.clone()).unwrap())
                .collect::<Vec<_>>(),
            ["1", "2", "1", "1", "3", "1", "2"]
        );
        assert!(exists_for_game(&mock, (), 1));
        assert!(exists_for_game(&mock, (), 2));
        assert!(exists_for_game(&mock, (), 3));
        assert!(!exists_for_game(&mock, (), 4));
        assert!(!exists_for_game(&mock, (), 0));
        assert!(!exists_for_game(&mock, (), 99));

        mock.lookups.set(0);
        assert!(!exists(&mock, 0));
        assert!(!exists(&mock, -1));
        assert_eq!(mock.lookups.get(), 0);
        assert!(exists(&mock, 2));
        assert!(!exists(&mock, 99));
        assert_eq!(mock.lookups.get(), 2);
    }

    #[test]
    fn strings_of_ids() {
        let mock = mock();
        let ids: [&[u8]; 6] = [b"2", b"1", b"99", b"3", b"4", b"2"];
        let language = Cell::new(0);
        let mut calls = || {
            language.set(language.get() + 1);
            0
        };
        let localized = string_from_ids(&mock, &ids, true, &mut calls);
        assert_eq!(
            String::from_utf8(localized).unwrap(),
            "Action / Race, Action, Action / Empty, , Action / Race"
        );
        // The locale is only asked once for the whole list.
        assert_eq!(language.get(), 1);

        // English only never asks the locale.
        language.set(0);
        let english = string_from_ids(&mock, &[&b"2"[..], b"99"], false, &mut calls);
        assert_eq!(String::from_utf8(english).unwrap(), "Action / Race");
        assert_eq!(language.get(), 0);

        // Only unknown ids never ask it either.
        let none = string_from_ids(&mock, &[b"99"], true, &mut calls);
        assert!(none.is_empty());
        assert_eq!(language.get(), 0);

        // Empty names keep the old join: no separator before what follows an empty result.
        let empty_first = string_from_ids(&mock, &[b"4", b"1"], false, || 0);
        assert_eq!(String::from_utf8(empty_first).unwrap(), "Action");

        // Each localized name falls back to English when its translation is empty.
        for (language, expected) in [
            (1usize, "Action / Course, Action, Action / Empty"),
            (2, "Ação / Race, Ação, Ação / Empty"),
            (3, "Action / Race, Action, Action / Empty"),
            (4, "Acción / Race, Acción, Acción / Empty"),
            (5, "アクション / Race, アクション, アクション / Empty"),
        ] {
            let got = string_from_ids(&mock, &[b"2", b"1", b"3"], true, || language);
            assert_eq!(String::from_utf8(got).unwrap(), expected);
        }
    }

    #[test]
    fn cached_locale_is_read_once() {
        let cache = LocaleCache::new();
        let mut calls = 0;
        let value = cache.get(|| {
            calls += 1;
            b"fr_FR".to_vec()
        });
        assert_eq!(value, 1);
        assert_eq!(calls, 1);
        let value = cache.get(|| {
            calls += 1;
            b"de_DE".to_vec()
        });
        assert_eq!(value, 1);
        assert_eq!(calls, 1);
        assert_eq!(LocaleCache::new().get(|| b"de_DE".to_vec()), 3);
        assert_eq!(LocaleCache::new().get(|| b"".to_vec()), 0);
    }

    #[test]
    fn names_by_locale_and_lookup() {
        let names = [
            &b"English"[..],
            b"Francais",
            b"Deutsch",
            b"Espanol",
            b"Portugues",
            b"Nihongo",
        ];
        for (locale, expected) in [(0, 0), (1, 1), (2, 4), (3, 2), (4, 3), (5, 5), (9, 0)] {
            assert_eq!(localized_index(locale, &names), expected);
        }
        let missing = [&b"English"[..], b"", b"Deutsch", b"", b"", b""];
        assert_eq!(localized_index(1, &missing), 0);
        assert_eq!(localized_index(3, &missing), 2);
        assert_eq!(localized_index(4, &missing), 0);

        let mock = mock();
        let genres =
            genres_from_xml("<genres><genre><id>7</id><nom_en>Puzzle</nom_en></genre></genres>");
        assert_eq!(from_name(None, &mock, b"Puzzle"), None);
        assert_eq!(from_name(Some(&genres), &mock, b"puzzle"), None);
        mock.lookup.borrow_mut().insert(7, 0);
        assert_eq!(from_name(Some(&genres), &mock, b"PUZZLE"), Some(0));
        mock.lookup.borrow_mut().insert(0, 3);
        assert_eq!(from_name(Some(&genres), &mock, b"other"), Some(3));
    }
}
