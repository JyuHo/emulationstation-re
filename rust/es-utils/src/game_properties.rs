//! What the themes can show of a game, besides the fields of its list.

use crate::numbers::{to_float, to_integer};

/// Where the parts in brackets of a name start: the region, the version... The length of the name if there are none.
pub fn extra_place(name: &[u8]) -> usize {
    let place = name.iter().position(|byte| matches!(byte, b'(' | b'['));
    place.unwrap_or(name.len())
}

/// The stars of a rating between 0 and 1.
pub fn stars(rating: &[u8]) -> u8 {
    (to_float(rating).clamp(0.0, 1.0) * 5.0 + 0.5) as u8
}

#[derive(Debug, PartialEq, Eq)]
pub enum Players<'a> {
    /// The part of a text like `1-4` or `2+`
    Text(&'a [u8]),
    Count(i32),
}

/// How many can play together.
pub fn players(text: &[u8]) -> Players<'_> {
    let last = |wanted| text.iter().rposition(|&byte| byte == wanted);
    if let Some(place) = last(b'+') {
        Players::Text(&text[..place])
    } else if let Some(place) = last(b'-') {
        Players::Text(&text[place + 1..])
    } else {
        Players::Count(to_integer(text).clamp(1, 9))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn names() {
        for (name, short) in [
            ("Game (Europe) [!]", "Game "),
            ("Game [b] (x)", "Game "),
            ("Game)", "Game)"),
            ("", ""),
        ] {
            assert_eq!(&name[..extra_place(name.as_bytes())], short);
        }
    }

    #[test]
    fn ratings() {
        let ratings = [
            ("", 0),
            ("0.09", 0),
            ("0.1", 1),
            ("0.5", 3),
            ("1", 5),
            ("7", 5),
            ("-1", 0),
        ];
        for (rating, count) in ratings {
            assert_eq!(stars(rating.as_bytes()), count, "{rating}");
        }
    }

    #[test]
    fn numbers_of_players() {
        assert_eq!(players(b"1-4"), Players::Text(b"4"));
        assert_eq!(players(b"2+"), Players::Text(b"2"));
        assert_eq!(players(b"1-2+"), Players::Text(b"1-2"));
        assert_eq!(players(b"2-"), Players::Text(b""));
        for (text, count) in [(&b"3"[..], 3), (b"", 1), (b"0", 1), (b"16", 9)] {
            assert_eq!(players(text), Players::Count(count));
        }
    }
}
