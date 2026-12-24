//! The order of the games in the lists.

use crate::compare::compare_ignore_case;
use crate::metadata::{Id, Metadata};
use crate::numbers::to_float;
use crate::text::trim;
use std::cmp::Ordering;

/// Each one has the number of its ascending order in `FileSorts::SortId`, that the settings keep, divided by two.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Sort {
    Name,
    Rating,
    TimesPlayed,
    LastPlayed,
    Players,
    ReleaseDate,
    Genre,
    Developer,
    Publisher,
    System,
    /// The date of the file.
    Created,
    GameTime,
    SystemThenYear,
    YearThenSystem,
}

const SORTS: [Sort; 14] = [
    Sort::Name,
    Sort::Rating,
    Sort::TimesPlayed,
    Sort::LastPlayed,
    Sort::Players,
    Sort::ReleaseDate,
    Sort::Genre,
    Sort::Developer,
    Sort::Publisher,
    Sort::System,
    Sort::Created,
    Sort::GameTime,
    Sort::SystemThenYear,
    Sort::YearThenSystem,
];

impl Sort {
    /// The sort of this number, and whether it is descending. By name if there is none.
    pub fn from_number(number: usize) -> (Self, bool) {
        match SORTS.get(number / 2) {
            Some(sort) => (*sort, number % 2 == 1),
            None => (Self::Name, false),
        }
    }
}

/// A game or a folder.
pub struct Item<'a> {
    pub fields: &'a Metadata,
    /// The one that the list shows.
    pub name: &'a [u8],
    pub system: &'a [u8],
    pub created: &'a [u8],
    pub is_folder: bool,
    pub is_favorite: bool,
    /// How far it is from what the user searches.
    pub score: i32,
}

#[derive(Clone, Copy, Default)]
pub struct Rules<'a> {
    pub favorites_first: bool,
    pub folders_first: bool,
    /// The closest games to the search are first, and the sort is always ascending. The other rules do not count.
    pub by_score: bool,
    /// The words to ignore at the start of the names.
    pub articles: &'a [&'a [u8]],
}

/// What a sort compares, found only once for each game.
enum Key<'a> {
    Text(&'a [u8]),
    /// Compared as bytes: the dates are written from the year to the second.
    Date(&'a [u8]),
    Integer(i32),
    Real(f32),
    SystemThenYear(&'a [u8], &'a [u8], &'a [u8]),
    YearThenSystem(&'a [u8], &'a [u8], &'a [u8]),
}

fn compare_text(a: &[u8], b: &[u8]) -> Ordering {
    compare_ignore_case(a, b).cmp(&0)
}

impl<'a> Key<'a> {
    fn new(item: &Item<'a>, sort: Sort, articles: &[&[u8]]) -> Self {
        let field = |id| item.fields.get(id);
        // only the games are played
        let played = |id| match item.is_folder {
            true => 0,
            false => leading_integer(field(id)),
        };
        let date = field(Id::ReleaseDate);
        let year = &date[..date.len().min(4)];
        match sort {
            Sort::Name => {
                let name = match field(Id::SortName) {
                    b"" => item.name,
                    name => name,
                };
                Self::Text(without_article(name, articles))
            }
            Sort::Rating => Self::Real(to_float(field(Id::Rating))),
            Sort::TimesPlayed => Self::Integer(played(Id::PlayCount)),
            Sort::GameTime => Self::Integer(played(Id::GameTime)),
            Sort::Players => Self::Integer(leading_integer(field(Id::Players))),
            Sort::LastPlayed => Self::Date(field(Id::LastPlayed)),
            Sort::ReleaseDate => Self::Date(date),
            Sort::Created => Self::Date(item.created),
            Sort::Genre => Self::Text(field(Id::Genre)),
            Sort::Developer => Self::Text(field(Id::Developer)),
            Sort::Publisher => Self::Text(field(Id::Publisher)),
            Sort::System => Self::Text(item.system),
            Sort::SystemThenYear => Self::SystemThenYear(item.system, year, item.name),
            Sort::YearThenSystem => Self::YearThenSystem(item.system, year, item.name),
        }
    }

    /// Both come from the same sort.
    fn compare(&self, other: &Self) -> Ordering {
        match (self, other) {
            (Self::Text(a), Self::Text(b)) => compare_text(a, b),
            (Self::Date(a), Self::Date(b)) => a.cmp(b),
            (Self::Integer(a), Self::Integer(b)) => a.cmp(b),
            (Self::Real(a), Self::Real(b)) => a.partial_cmp(b).unwrap_or(Ordering::Equal),
            (Self::SystemThenYear(a, year, name), Self::SystemThenYear(b, other_year, other)) => {
                compare_text(a, b)
                    .then_with(|| year.cmp(other_year))
                    .then_with(|| compare_text(name, other))
            }
            (Self::YearThenSystem(a, year, name), Self::YearThenSystem(b, other_year, other)) => {
                year.cmp(other_year)
                    .then_with(|| compare_text(a, b))
                    .then_with(|| compare_text(name, other))
            }
            _ => Ordering::Equal,
        }
    }
}

/// The places of the items once they are sorted. The equal ones stay in their order, or in the opposite one if the
/// sort is descending.
pub fn order(items: &[Item], number: usize, rules: &Rules) -> Vec<u32> {
    let (sort, is_descending) = Sort::from_number(number);
    let keys = items
        .iter()
        .map(|item| Key::new(item, sort, rules.articles));
    let keys: Vec<Key> = keys.collect();
    let mut places: Vec<u32> = (0..items.len() as u32).collect();
    places.sort_unstable_by(|a, b| {
        let (i, j) = (*a as usize, *b as usize);
        let by_key = || keys[i].compare(&keys[j]).then(a.cmp(b));
        if rules.by_score {
            return items[i].score.cmp(&items[j].score).then_with(by_key);
        }
        let first = |is_first: bool, a: bool, b: bool| match is_first {
            true => b.cmp(&a),
            false => Ordering::Equal,
        };
        first(
            rules.favorites_first,
            items[i].is_favorite,
            items[j].is_favorite,
        )
        .then_with(|| first(rules.folders_first, items[i].is_folder, items[j].is_folder))
        .then_with(|| match is_descending {
            true => by_key().reverse(),
            false => by_key(),
        })
    });
    places
}

/// The number that a text starts with, or 0.
fn leading_integer(text: &[u8]) -> i32 {
    let text = text.trim_ascii_start();
    let (is_negative, digits) = match text {
        [b'-', digits @ ..] => (true, digits),
        [b'+', digits @ ..] => (false, digits),
        _ => (false, text),
    };
    let digits = digits.iter().take_while(|byte| byte.is_ascii_digit());
    let value = digits.fold(0i32, |value, digit| {
        value
            .saturating_mul(10)
            .saturating_add(i32::from(digit - b'0'))
    });
    if is_negative {
        -value
    } else {
        value
    }
}

/// `The Game` gives `Game`.
fn without_article<'a>(name: &'a [u8], articles: &[&[u8]]) -> &'a [u8] {
    if articles.is_empty() {
        return name;
    }
    let trimmed = trim(name);
    let is_space = |byte: &u8| matches!(byte, b' ' | b'\t' | b'\r' | b'\n');
    let Some(end) = trimmed.iter().position(is_space) else {
        return name;
    };
    let word = &trimmed[..end];
    let is_article = |article: &&[u8]| compare_ignore_case(article, word) == 0;
    if articles.iter().any(is_article) {
        trim(&trimmed[end..])
    } else {
        name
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

    fn item<'a>(fields: &'a Metadata, name: &'a str) -> Item<'a> {
        Item {
            fields,
            name: name.as_bytes(),
            system: b"",
            created: b"",
            is_folder: false,
            is_favorite: false,
            score: 0,
        }
    }

    #[test]
    fn names() {
        let empty = game(&[]);
        let renamed = game(&[(Id::SortName, "0 first")]);
        let items = [
            item(&empty, "the Zoo"),
            item(&empty, "Éa"),
            item(&empty, "b"),
            item(&empty, "B"),
            item(&renamed, "y"),
        ];
        assert_eq!(order(&items, 0, &Rules::default()), [4, 2, 3, 0, 1]);
        assert_eq!(order(&items, 1, &Rules::default()), [1, 0, 3, 2, 4]);
        assert_eq!(order(&items, 999, &Rules::default()), [4, 2, 3, 0, 1]);
    }

    #[test]
    fn articles() {
        let articles: [&[u8]; 2] = [b"A", b"THE"];
        for (name, expected) in [
            (" the  Zoo ", "Zoo"),
            ("Theme Park", "Theme Park"),
            ("the", "the"),
            ("A Boy", "Boy"),
            ("", ""),
        ] {
            assert_eq!(
                without_article(name.as_bytes(), &articles),
                expected.as_bytes()
            );
        }
    }

    #[test]
    fn numbers() {
        for (text, value) in [("1-4", 1), (" 12", 12), ("-3x", -3), ("", 0), ("x", 0)] {
            assert_eq!(leading_integer(text.as_bytes()), value);
        }
        assert_eq!(leading_integer(b"99999999999"), i32::MAX);
    }

    #[test]
    fn folders_are_never_played() {
        let (once, never) = (game(&[(Id::PlayCount, "1")]), game(&[]));
        let mut items = [item(&once, ""), item(&never, ""), item(&once, "")];
        items[2].is_folder = true;
        assert_eq!(order(&items, 4, &Rules::default()), [1, 2, 0]);
    }

    #[test]
    fn groups() {
        let (low, high) = (game(&[(Id::Rating, "0.1")]), game(&[(Id::Rating, "0.9")]));
        let mut items = [
            item(&high, ""),
            item(&low, ""),
            item(&high, ""),
            item(&low, ""),
        ];
        items[1].is_favorite = true;
        items[2].is_folder = true;
        items[3].score = -1;
        let rules = Rules {
            favorites_first: true,
            folders_first: true,
            ..Rules::default()
        };
        assert_eq!(order(&items, 2, &rules), [1, 2, 3, 0]);
        assert_eq!(order(&items, 3, &rules), [1, 2, 0, 3]);
        let rules = Rules {
            by_score: true,
            ..rules
        };
        assert_eq!(order(&items, 3, &rules), [3, 1, 0, 2]);
    }
}
