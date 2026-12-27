//! The page that changes what ES knows about a game or a folder: its rows, what a scraper changes in them, and what the
//! user changed.

use crate::metadata::{Field, Host, Id, Kind, FIELDS};
use crate::numbers::to_float;
use std::collections::BTreeSet;

/// How a row is changed. The numbers are those of `EsMetadataEditor`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Editor {
    Line,
    Paragraph,
    Switch,
    Stars,
    Date,
    Elapsed,
    Tags,
    Genres,
    Picture,
    Video,
    /// A document or a picture.
    Document,
    /// Another game of the system.
    Parent,
}

fn editor(field: &Field) -> Editor {
    match (field.id, field.kind) {
        (Id::Tags, _) => Editor::Tags,
        (Id::GenreIds, _) => Editor::Genres,
        (Id::Video, _) => Editor::Video,
        (Id::Manual | Id::Magazine | Id::Map, _) => Editor::Document,
        (Id::ParentGame, _) => Editor::Parent,
        (_, Kind::Path) => Editor::Picture,
        (_, Kind::Boolean) => Editor::Switch,
        (_, Kind::Rating) => Editor::Stars,
        (_, Kind::Date) => Editor::Date,
        (_, Kind::Time) => Editor::Elapsed,
        (_, Kind::LongText) => Editor::Paragraph,
        _ => Editor::Line,
    }
}

/// The rows of the page. The names of the genres are not one: they follow the genres.
pub fn rows(is_folder: bool) -> impl Iterator<Item = (Id, Editor)> {
    FIELDS
        .iter()
        .filter(|field| !field.is_statistic && field.id != Id::Genre)
        .filter(move |field| field.is_for_folders || !is_folder)
        .map(|field| (field.id, editor(field)))
}

/// If the page takes what a scraper found. No scraper knows some of the fields: they keep what the user wrote.
pub fn takes(field: &Field, found: &[u8]) -> bool {
    match (field.id, field.kind) {
        _ if field.is_statistic => false,
        (Id::Favorite | Id::Hidden, _) => false,
        (Id::SortName | Id::Tags | Id::GenreIds | Id::Language | Id::Region, _) => {
            !found.is_empty()
        }
        (_, Kind::Path) => !found.is_empty(),
        (_, Kind::Rating) => to_float(found) >= 0.0,
        _ => true,
    }
}

/// What the game keeps of a value of the page: the one of a game without a date is a date of 1970.
pub fn kept<'a>(field: &Field, shown: &'a [u8], host: &impl Host) -> &'a [u8] {
    if field.kind == Kind::Date && host.time(shown) == 0 {
        field.default.as_bytes()
    } else {
        shown
    }
}

/// If the user changed a value. It can be written in another way: "0.5" and "0.500000", a date without its hour.
pub fn is_changed(field: &Field, stored: &[u8], shown: &[u8], host: &impl Host) -> bool {
    match (field.id, field.kind) {
        (Id::Tags | Id::GenreIds, _) => list(stored) != list(shown),
        (_, Kind::Rating) => (to_float(stored) - to_float(shown)).abs() >= 0.000_001,
        (_, Kind::Date | Kind::Time) => host.time(stored) != host.time(shown),
        _ => stored != shown,
    }
}

fn list(names: &[u8]) -> BTreeSet<&[u8]> {
    let names = names.split(|byte| *byte == b',');
    names.filter(|name| !name.is_empty()).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::metadata::find;

    /// In a country where 1970 does not start at midnight.
    struct TestHost;

    impl Host for TestHost {
        fn home(&self) -> &[u8] {
            b""
        }
        fn resolve(&self, path: &[u8], _: &[u8]) -> Vec<u8> {
            path.to_vec()
        }
        fn exists(&self, _: &[u8]) -> bool {
            true
        }
        fn time(&self, text: &[u8]) -> i64 {
            match text {
                b"not-a-date-time" | b"" | b"19700101T090000" => 0,
                _ => text
                    .iter()
                    .take(8)
                    .fold(0, |sum, digit| sum * 10 + i64::from(digit - b'0')),
            }
        }
        fn date(&self, _: i64) -> Vec<u8> {
            Vec::new()
        }
    }

    fn field(key: &str) -> &'static Field {
        find(key.as_bytes()).unwrap()
    }

    #[test]
    fn a_folder_has_fewer_rows() {
        let game: Vec<_> = rows(false).collect();
        let folder: Vec<_> = rows(true).collect();
        assert!(folder.len() < game.len());
        assert!(folder.iter().all(|row| game.contains(row)));
        assert_eq!(game[0], (Id::Name, Editor::Line));
        assert!(game.contains(&(Id::GenreIds, Editor::Genres)));
        assert!(game.contains(&(Id::Manual, Editor::Document)));
        assert!(!game
            .iter()
            .any(|(id, _)| matches!(id, Id::Genre | Id::Core | Id::PlayCount)));
    }

    #[test]
    fn a_scraper_does_not_erase_what_it_does_not_know() {
        for key in [
            "sortname", "tags", "genres", "lang", "region", "parent", "bezel", "image",
        ] {
            assert!(!takes(field(key), b""), "{key}");
            assert!(takes(field(key), b"1"), "{key}");
        }
        assert!(takes(field("developer"), b""));
        assert!(!takes(field("favorite"), b"true"));
        assert!(!takes(field("playcount"), b"3"));
        assert!(!takes(field("rating"), b"-1.000000") && takes(field("rating"), b"0"));
    }

    #[test]
    fn the_same_value_can_be_written_in_two_ways() {
        let same =
            |key, stored: &[u8], shown: &[u8]| !is_changed(field(key), stored, shown, &TestHost);
        assert!(same("rating", b"0.500000", b"0.5") && !same("rating", b"0.5", b"0.6"));
        assert!(same("releasedate", b"not-a-date-time", b"19700101T090000"));
        assert!(same("releasedate", b"19950801", b"19950801T000000"));
        assert!(!same("releasedate", b"19950801", b"19960801T000000"));
        assert!(same("genres", b"257,3", b"3,257") && !same("genres", b"257", b""));
        assert!(same("name", b"A", b"A") && !same("name", b"A", b"a"));
        assert_eq!(
            kept(field("releasedate"), b"19700101T090000", &TestHost),
            b"not-a-date-time"
        );
        assert_eq!(
            kept(field("releasedate"), b"19950801T000000", &TestHost),
            b"19950801T000000"
        );
        assert_eq!(
            kept(field("name"), b"19700101T090000", &TestHost),
            b"19700101T090000"
        );
    }
}
