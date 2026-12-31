//! The games that `RetroAchievements` knows.

use crate::json::{Json, Value};
use crate::json_view::View;
use crate::numbers::to_integer;
use crate::text::trim;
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

/// An achievement of the running game, as the web dashboard shows it.
pub struct RunningAchievement<'a> {
    pub id: &'a [u8],
    pub title: &'a [u8],
    pub description: &'a [u8],
    pub points: &'a [u8],
    pub badge_name: &'a [u8],
    pub date_earned: &'a [u8],
    pub date_earned_hardcore: &'a [u8],
}

/// Hardcore mode only counts hardcore unlocks.
pub fn is_earned(date_earned: &[u8], date_earned_hardcore: &[u8], hardcore: bool) -> bool {
    !date_earned_hardcore.is_empty() || (!hardcore && !date_earned.is_empty())
}

/// The badge of an achievement, locked while it is not earned.
pub fn running_badge_url(name: &[u8], earned: bool) -> Vec<u8> {
    [
        b"https://media.retroachievements.org/Badge/".as_slice(),
        name,
        if earned { b".png" } else { b"_lock.png" },
    ]
    .concat()
}

/// The progress of the running game as the web API answers it: the unlocked achievements first, or an empty object
/// when there is nothing to show.
pub fn running_json(
    has_progress: bool,
    hardcore: bool,
    won_softcore: i32,
    won_hardcore: i32,
    total: i32,
    achievements: &[RunningAchievement],
) -> Vec<u8> {
    let mut json = Json::new();
    if has_progress {
        let set_bool = |json: &mut Json, name: &[u8], value: bool| {
            let field = json.get_or_add(0, name);
            json.set(field, Value::Bool(value));
        };
        let set_int = |json: &mut Json, name: &[u8], value: i32| {
            let field = json.get_or_add(0, name);
            json.set(field, Value::Integer(i64::from(value)));
        };
        set_bool(&mut json, b"hardcore", hardcore);
        set_int(
            &mut json,
            b"won",
            if hardcore { won_hardcore } else { won_softcore },
        );
        set_int(&mut json, b"total", total);

        let list = json.get_or_add(0, b"achievements");
        json.set(list, Value::Array(Vec::new()));
        let earned: Vec<&RunningAchievement> = achievements
            .iter()
            .filter(|item| is_earned(item.date_earned, item.date_earned_hardcore, hardcore))
            .collect();
        let unearned: Vec<&RunningAchievement> = achievements
            .iter()
            .filter(|item| !is_earned(item.date_earned, item.date_earned_hardcore, hardcore))
            .collect();
        for item in earned.into_iter().chain(unearned) {
            let is_earned = is_earned(item.date_earned, item.date_earned_hardcore, hardcore);
            let entry = json.push(list);
            for (name, text) in [
                ("id", item.id),
                ("title", trim(item.title)),
                ("description", trim(item.description)),
            ] {
                let field = json.get_or_add(entry, name.as_bytes());
                json.set(field, Value::Text(text.to_vec()));
            }
            let points = json.get_or_add(entry, b"points");
            json.set(points, Value::Integer(i64::from(to_integer(item.points))));
            let image = json.get_or_add(entry, b"image");
            json.set(
                image,
                Value::Text(running_badge_url(item.badge_name, is_earned)),
            );
            let earned_field = json.get_or_add(entry, b"earned");
            json.set(earned_field, Value::Bool(is_earned));
        }
    }
    json.to_text(0, Some(4))
}

/// Whether RetroAchievements is active for the running game.
pub fn cheevos_active(username: &[u8], setting: &[u8], cheevos_id: &[u8], supported: bool) -> bool {
    !username.is_empty() && setting == b"1" && to_integer(cheevos_id) > 0 && supported
}

/// One RetroAchievements request a minute per game at most.
pub fn running_refresh_due(id: i32, cached_id: i32, elapsed_seconds: f64) -> bool {
    id != cached_id || elapsed_seconds > 60.0
}

/// After a refresh, whether the new answer replaces the cached one.
pub fn running_keep_cache(new_id: i32, requested_id: i32, cached_id: i32) -> bool {
    new_id == requested_id || requested_id != cached_id
}

/// Whether the cached answer can be shown for this game.
pub fn running_can_show(
    cached_id: i32,
    requested_id: i32,
    achievement_count: usize,
    total: i32,
) -> bool {
    cached_id == requested_id && achievement_count > 0 && total > 0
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

    #[test]
    fn running_progress() {
        let item = |id: &'static [u8], earned: &'static [u8], hardcore_earned: &'static [u8]| {
            RunningAchievement {
                id,
                title: b"  Title ".as_slice(),
                description: b" Desc ".as_slice(),
                points: b"15".as_slice(),
                badge_name: b"badge".as_slice(),
                date_earned: earned,
                date_earned_hardcore: hardcore_earned,
            }
        };
        assert!(!is_earned(b"", b"", true));
        assert!(is_earned(b"2024", b"", false));
        assert!(!is_earned(b"2024", b"", true));
        assert!(is_earned(b"", b"2024", true));
        assert_eq!(
            running_badge_url(b"badge", true),
            b"https://media.retroachievements.org/Badge/badge.png"
        );
        assert_eq!(
            running_badge_url(b"badge", false),
            b"https://media.retroachievements.org/Badge/badge_lock.png"
        );
        assert_eq!(running_json(false, false, 1, 1, 2, &[]), b"{}");
        let items = [
            item(b"a", b"2024", b""),
            item(b"b", b"", b"2024"),
            item(b"c", b"", b""),
        ];
        let json = String::from_utf8(running_json(true, true, 1, 2, 3, &items)).unwrap();
        assert!(json.starts_with("{\n    \"hardcore\": true,\n    \"won\": 2,\n    \"total\": 3,"));
        let b = json.find("\"id\": \"b\"").unwrap();
        let a = json.find("\"id\": \"a\"").unwrap();
        let c = json.find("\"id\": \"c\"").unwrap();
        assert!(b < a && a < c);
        assert!(json.contains("\"title\": \"Title\""));
        assert!(json.contains("\"description\": \"Desc\""));
        assert!(json.contains("\"points\": 15"));
        assert!(json.contains("\"image\": \"https://media.retroachievements.org/Badge/badge.png\""));
        assert!(json.contains("\"earned\": true"));
        let json = String::from_utf8(running_json(true, false, 1, 2, 3, &items)).unwrap();
        assert!(json.contains("\"won\": 1"));
        let c_earned = json.rfind("\"earned\": false").unwrap();
        let b_earned = json.find("\"id\": \"b\"").unwrap();
        assert!(b_earned < c_earned);
    }

    #[test]
    fn running_game_rules() {
        assert!(cheevos_active(b"user", b"1", b"42", true));
        assert!(!cheevos_active(b"", b"1", b"42", true));
        assert!(!cheevos_active(b"user", b"0", b"42", true));
        assert!(!cheevos_active(b"user", b"1", b"0", true));
        assert!(!cheevos_active(b"user", b"1", b"x", true));
        assert!(!cheevos_active(b"user", b"1", b"42", false));
        assert!(running_refresh_due(1, 0, 0.0));
        assert!(!running_refresh_due(1, 1, 60.0));
        assert!(running_refresh_due(1, 1, 60.001));
        assert!(running_keep_cache(1, 1, 2));
        assert!(running_keep_cache(9, 1, 0));
        assert!(!running_keep_cache(9, 1, 1));
        assert!(running_keep_cache(9, 1, 2));
        assert!(running_can_show(1, 1, 2, 3));
        assert!(!running_can_show(1, 2, 2, 3));
        assert!(!running_can_show(1, 1, 0, 3));
        assert!(!running_can_show(1, 1, 2, 0));
    }
}
