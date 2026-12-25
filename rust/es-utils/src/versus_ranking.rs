//! The ranking of the matches: what ES says to the server (`server/`) while a match is played, and the best players that the
//! server gives. The server counts a match when both computers say the same.

use crate::json::Json;
use crate::json_view::View;
use crate::json_write::Writer;
use crate::online::Key;
use crate::versus_room::player_name;

const LONGEST_NAME: usize = 16;

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Stage {
    /// Between two matches
    #[default]
    Idle,
    Started,
    /// At least one round was won: who leaves now loses
    Rounds,
}

/// What this computer saw since the start
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Progress {
    /// For each match, `W`on, `L`ost, `D`rawn or `A`bandoned
    pub results: Vec<u8>,
    pub stage: Stage,
}

pub fn news(ticket: &[u8], results: &[u8], stage: Stage, left: bool) -> Vec<u8> {
    let stage: &[u8] = match stage {
        Stage::Idle => b"idle",
        Stage::Started => b"started",
        Stage::Rounds => b"rounds",
    };
    let mut json = Writer::new(None);
    json.open(b'{');
    for (name, text) in [("ticket", ticket), ("results", results), ("stage", stage)] {
        json.key(name.as_bytes());
        json.text(text);
    }
    json.key(b"left");
    json.plain(left);
    json.close(b'}');
    json.as_text().to_vec()
}

/// What these matches changed for the player
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Gain {
    pub counted: u32,
    pub rating: i32,
    pub change: i32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Standing {
    Open(Gain),
    /// Nothing will change anymore
    Over(Gain),
    /// This match is not for the ranking
    Unknown,
}

#[allow(clippy::cast_possible_truncation)]
fn rounded(value: View) -> i32 {
    // out of its limits, a number stops at them
    value.number().unwrap_or(0.0).round() as i32
}

/// None when it is not an answer of the server
pub fn standing(answer: &[u8]) -> Option<Standing> {
    let json = Json::parse(answer).ok()?;
    let answer = View::root(&json);
    let gain = Gain {
        counted: answer.get("counted").integer().unwrap_or(0),
        rating: rounded(answer.get("rating")),
        change: rounded(answer.get("change")),
    };
    match answer.field("state") {
        b"open" => Some(Standing::Open(gain)),
        b"over" => Some(Standing::Over(gain)),
        b"unknown" => Some(Standing::Unknown),
        _ => None,
    }
}

/// Asks for the ranking of a game. With a key, also for the place of this player.
pub fn question(game: &[u8], key: Option<&Key>) -> Vec<u8> {
    let mut json = Writer::new(None);
    json.open(b'{');
    json.key(b"game");
    json.text(game);
    if let Some(key) = key {
        json.key(b"token");
        json.text(&key.token());
    }
    json.close(b'}');
    json.as_text().to_vec()
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Record {
    pub rating: i32,
    pub won: u32,
    pub lost: u32,
    pub drawn: u32,
}

#[derive(Debug, PartialEq, Eq)]
pub struct Line {
    pub name: Vec<u8>,
    pub avatar: Vec<u8>,
    pub color: u8,
    pub record: Record,
}

/// The one who asks
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Own {
    /// From 1, or 0 before enough matches
    pub place: u32,
    /// How many more matches before a place
    pub missing: u32,
    pub record: Record,
}

#[derive(Debug, PartialEq, Eq)]
pub struct Ranking {
    /// The best one first
    pub players: Vec<Line>,
    /// None for somebody who did not play this game
    pub own: Option<Own>,
}

fn record(player: View) -> Record {
    let count = |name| player.get(name).integer().unwrap_or(0);
    Record {
        rating: rounded(player.get("rating")),
        won: count("won"),
        lost: count("lost"),
        drawn: count("drawn"),
    }
}

/// None when it is not an answer of the server
pub fn ranking(answer: &[u8]) -> Option<Ranking> {
    let json = Json::parse(answer).ok()?;
    let answer = View::root(&json);
    let players = answer.get("players");
    if !players.is_array() {
        return None;
    }
    let line = |player: View| Line {
        name: player_name(player.field("name"), LONGEST_NAME),
        avatar: player.field("avatar").to_vec(),
        color: player.get("color").integer().unwrap_or(0),
        record: record(player),
    };
    let you = answer.get("you");
    Some(Ranking {
        players: players.items().map(line).collect(),
        own: you.is_object().then(|| Own {
            place: you.get("place").integer().unwrap_or(0),
            missing: you.get("missing").integer().unwrap_or(0),
            record: record(you),
        }),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_said() {
        let text = |text: Vec<u8>| String::from_utf8(text).unwrap();
        assert_eq!(
            text(news(b"0a", b"WL", Stage::Rounds, true)),
            r#"{"ticket":"0a","results":"WL","stage":"rounds","left":true}"#
        );
        assert_eq!(text(question(b"kof98", None)), r#"{"game":"kof98"}"#);
        let key = Key::read(b"0123-4567-89ab-cdef-ghjk").unwrap();
        let token = text(key.token());
        assert!(text(question(b"kof98", Some(&key))).contains(&token));
    }

    #[test]
    fn standings() {
        let gain = Gain {
            counted: 2,
            rating: 1512,
            change: -8,
        };
        let answer =
            |state| format!(r#"{{"state":"{state}","counted":2,"rating":1511.6,"change":-8.4}}"#);
        assert_eq!(
            standing(answer("open").as_bytes()),
            Some(Standing::Open(gain))
        );
        assert_eq!(
            standing(answer("over").as_bytes()),
            Some(Standing::Over(gain))
        );
        assert_eq!(standing(br#"{"state":"unknown"}"#), Some(Standing::Unknown));
        assert_eq!(standing(br#"{"error":"x"}"#), None);
        assert_eq!(standing(b"<html>"), None);
    }

    #[test]
    fn rankings() {
        let answer = br#"{"players":[{"name":"Ken\n","avatar":"cat","color":2,"rating":1600.4,"won":9,"lost":2,"drawn":1}],
            "you":{"rating":1e99,"won":1,"lost":0,"drawn":0,"missing":9}}"#;
        let Ranking { players, own } = ranking(answer).unwrap();
        let record = Record {
            rating: 1600,
            won: 9,
            lost: 2,
            drawn: 1,
        };
        assert_eq!(
            (&players[0].name[..], &players[0].avatar[..]),
            (&b"Ken"[..], &b"cat"[..])
        );
        assert_eq!((players[0].color, players[0].record), (2, record));
        let own = own.unwrap();
        assert_eq!(
            (own.place, own.missing, own.record.rating),
            (0, 9, i32::MAX)
        );
        assert_eq!(ranking(br#"{"players":[]}"#).unwrap().own, None);
        assert_eq!(ranking(b"{}"), None);
        assert_eq!(ranking(b"<html>"), None);
    }
}
