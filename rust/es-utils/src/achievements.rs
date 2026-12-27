//! The games that `RetroAchievements` knows.

use crate::json::Json;
use crate::json_view::View;
use crate::numbers::to_integer;
use std::collections::HashSet;

/// The hashes of the official games, in uppercase, with the numbers of the games. `official` is the list of the
/// official games, and `library` the one of all the hashes.
pub fn hashes(official: &[u8], library: &[u8]) -> Vec<(Vec<u8>, i32)> {
    let official = Json::parse(official).unwrap_or_default();
    let games = View::root(&official).get("Response").fields();
    let games: HashSet<i32> = games.map(|game| to_integer(game.name())).collect();

    let library = Json::parse(library).unwrap_or_default();
    let hashes = View::root(&library).get("MD5List").fields();
    let hash = |hash: View| {
        let game = hash.integer().filter(|game| games.contains(game))?;
        Some((hash.name().to_ascii_uppercase(), game))
    };
    hashes.filter_map(hash).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn official_games_only() {
        let official = br#"{"Response":{"1":"Sonic","3":7}}"#;
        let library = br#"{"MD5List":{"0a":1,"0b":2,"0c":3,"0d":"1"}}"#;
        assert_eq!(
            hashes(official, library),
            [(b"0A".to_vec(), 1), (b"0C".to_vec(), 3)]
        );
        for wrong in [
            "",
            "[]",
            r#"{"Response":[]}"#,
            r#"{"Response":null}"#,
            r#"{"MD5List":[1]}"#,
        ] {
            assert_eq!(hashes(wrong.as_bytes(), library), []);
            assert_eq!(hashes(official, wrong.as_bytes()), []);
        }
    }
}
