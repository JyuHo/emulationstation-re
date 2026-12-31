//! The flags of a game that are kept as texts in its metadata (`FileData::getFavorite`, `getHidden`, `getKidGame`,
//! `hasCheevos`).

use crate::numbers::to_integer;

pub fn is_favorite(value: &[u8]) -> bool {
    value == b"true"
}

pub fn is_hidden(value: &[u8]) -> bool {
    value == b"true"
}

/// A kid game is one that is not empty and not `false`.
pub fn is_kid_game(value: &[u8]) -> bool {
    !value.is_empty() && value != b"false"
}

/// A game has cheevos when its identifier is a positive number.
pub fn has_cheevos(id: &[u8]) -> bool {
    to_integer(id) > 0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn favorites_and_hidden() {
        for value in [&b"true"[..], b"TRUE", b"1", b"", b"false"] {
            assert_eq!(is_favorite(value), value == b"true");
            assert_eq!(is_hidden(value), value == b"true");
        }
    }

    #[test]
    fn kid_games() {
        assert!(!is_kid_game(b""));
        assert!(!is_kid_game(b"false"));
        assert!(is_kid_game(b"true"));
        assert!(is_kid_game(b"1"));
        assert!(is_kid_game(b"0"));
    }

    #[test]
    fn cheevos() {
        assert!(has_cheevos(b"1"));
        assert!(has_cheevos(b" 42 "));
        assert!(!has_cheevos(b"0"));
        assert!(!has_cheevos(b"-3"));
        assert!(!has_cheevos(b""));
        assert!(!has_cheevos(b"abc"));
    }
}
