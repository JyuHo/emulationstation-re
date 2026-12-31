//! The page where the user filters the games: the names of the filters and of their values.

use crate::game_filters::{Filter, FILTERS};
use crate::settings_page::{tr, Label};
use crate::text::trim;

/// Who uses ES: the last filters are not for everybody.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Mode {
    Full,
    Basic,
    Kid,
}

/// The filters of the page, in their order.
pub fn shown(mode: Mode) -> impl Iterator<Item = Filter> {
    let hidden = mode as usize;
    FILTERS[..FILTERS.len() - hidden]
        .iter()
        .map(|filter| filter.0)
}

pub const fn label(filter: Filter) -> Label {
    match filter {
        Filter::Downloaded => tr("DOWNLOADED"),
        Filter::Genre => tr("GENRE"),
        Filter::Family => tr("FAMILY"),
        Filter::Players => tr("PLAYERS"),
        Filter::Tag => tr("TAG"),
        Filter::Rating => tr("RATING"),
        Filter::Year => tr("YEAR"),
        Filter::KidGame => tr("KIDGAME"),
        Filter::Played => tr("ALREADY PLAYED"),
        Filter::Language => tr("LANGUAGE"),
        Filter::Region => tr("REGION"),
        Filter::Favorite => tr("FAVORITES"),
        Filter::Achievements => tr("HAS ACHIEVEMENTS"),
        Filter::Vertical => tr("VERTICAL"),
        Filter::LightGun => tr("LIGHTGUN"),
        Filter::Wheel => tr("STEERING WHEEL"),
        Filter::HasMedia => tr("HAVING MEDIAS"),
        Filter::MissingMedia => tr("MISSING MEDIAS"),
        Filter::Trackball => tr("TRACKBALL"),
        Filter::Spinner => tr("SPINNER"),
        Filter::Company => tr("PUBLISHER/DEVELOPER"),
    }
}

/// What the user can write on a game, with the sign that ES shows.
pub const TAGS: [(Label, &str); 9] = [
    (tr("FINISHED"), "\u{F11E}"),
    (tr("IN PROGRESS"), "\u{F144}"),
    (tr("DROPPED"), "\u{F04C}"),
    (tr("ON HOLD"), "\u{F079}"),
    (tr("SLOW"), "\u{F071}"),
    (tr("NOT WORKING"), "\u{F057}"),
    (tr("BUGGY"), "\u{F070}"),
    (tr("LIKED"), "\u{F087}"),
    (tr("DISLIKED"), "\u{F088}"),
];

/// The signs of the tags of a game, from `a,b`.
pub fn tag_signs(names: &[u8]) -> impl Iterator<Item = &'static str> + '_ {
    names.split(|byte| *byte == b',').filter_map(|name| {
        let name = trim(name);
        let found = TAGS.iter().find(|tag| tag.0.text.as_bytes() == name);
        found.map(|tag| tag.1)
    })
}

/// A value of a filter, as the page shows it: a sign or nothing, then a name to translate.
pub fn value(filter: Filter, key: &[u8]) -> (&'static str, &[u8]) {
    let name = match key {
        b"UNKNOWN" => tr("Unknown").text.as_bytes(),
        b"TRUE" => tr("YES").text.as_bytes(),
        b"FALSE" => tr("NO").text.as_bytes(),
        _ => key,
    };
    let sign = match filter {
        Filter::Tag => tag_signs(key).next(),
        _ => None,
    };
    (sign.unwrap_or(""), name)
}

/// A genre of the list.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Row<'a> {
    /// In the names that were given.
    pub place: usize,
    pub name: &'a [u8],
    /// Under its parent, that is in the list too.
    pub is_child: bool,
}

/// The genres, in the order of their names. A name is `parent / genre`, or nothing for a genre that ES does not know:
/// this one is left out.
pub fn genres<'a>(names: &[&'a [u8]]) -> Vec<Row<'a>> {
    let mut places: Vec<usize> = (0..names.len())
        .filter(|place| !names[*place].is_empty())
        .collect();
    places.sort_by_key(|place| names[*place]);

    let own_name = |name: &'a [u8]| {
        let slash = name.iter().position(|byte| *byte == b'/')?;
        let parent = trim(&name[..slash]);
        names.contains(&parent).then(|| trim(&name[slash + 1..]))
    };
    places
        .into_iter()
        .map(|place| {
            let own = own_name(names[place]);
            Row {
                place,
                name: own.unwrap_or(names[place]),
                is_child: own.is_some(),
            }
        })
        .collect()
}

/// The filters shown for the interface mode: kid mode hides the most, then a locked interface. The order of the checks
/// is the one of the page.
pub fn mode_for(is_kid: bool, is_full: bool) -> Mode {
    if is_kid {
        Mode::Kid
    } else if !is_full {
        Mode::Basic
    } else {
        Mode::Full
    }
}

/// Whether applying the page resets the system filter: when nothing is chosen, or when every system is.
pub fn resets_system_filter(has_selection: bool, selected_count: usize, total: usize) -> bool {
    !has_selection || total == selected_count
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_last_filters_are_not_for_everybody() {
        assert_eq!(shown(Mode::Full).last(), Some(Filter::Company));
        assert_eq!(shown(Mode::Basic).last(), Some(Filter::Spinner));
        assert_eq!(shown(Mode::Kid).last(), Some(Filter::Trackball));
        assert_eq!(shown(Mode::Full).count(), FILTERS.len());
    }

    #[test]
    fn a_tag_has_its_sign() {
        assert_eq!(
            value(Filter::Tag, b"SLOW"),
            ("\u{F071}", b"SLOW".as_slice())
        );
        assert_eq!(value(Filter::Tag, b"MINE"), ("", b"MINE".as_slice()));
        assert_eq!(value(Filter::Family, b"SLOW"), ("", b"SLOW".as_slice()));
        assert_eq!(value(Filter::Played, b"TRUE"), ("", b"YES".as_slice()));
        let signs: Vec<&str> = tag_signs(b"LIKED, MINE,SLOW").collect();
        assert_eq!(signs, ["\u{F087}", "\u{F071}"]);
    }

    #[test]
    fn genres_go_under_their_parent() {
        let names: [&[u8]; 7] = [
            b"Shooter / Vertical",
            b"Fight",
            b"",
            b"Fight / Vertical",
            b"Board / Cards",
            b"Shooter",
            b"Action",
        ];
        let rows: Vec<(usize, &[u8], bool)> = genres(&names)
            .iter()
            .map(|row| (row.place, row.name, row.is_child))
            .collect();
        let expected: [(usize, &[u8], bool); 6] = [
            (6, b"Action", false),
            (4, b"Board / Cards", false),
            (1, b"Fight", false),
            (3, b"Vertical", true),
            (5, b"Shooter", false),
            (0, b"Vertical", true),
        ];
        assert_eq!(rows, expected);
    }

    #[test]
    fn the_interface_mode_chooses_the_filters() {
        assert_eq!(mode_for(true, true), Mode::Kid);
        assert_eq!(mode_for(true, false), Mode::Kid);
        assert_eq!(mode_for(false, false), Mode::Basic);
        assert_eq!(mode_for(false, true), Mode::Full);
        assert!(resets_system_filter(false, 0, 3));
        assert!(resets_system_filter(true, 3, 3));
        assert!(!resets_system_filter(true, 2, 3));
        assert!(resets_system_filter(true, 0, 0));
    }
}
