//! The ranking of the challenges of ES, on the server of ES-ONLINE: what ES asks, with the best run of a player who
//! has a profile, and what the server answers.

use crate::json::Json;
use crate::json_view::View;
use crate::json_write::Writer;
use crate::online::Key;
use crate::versus_room::player_name;

const LONGEST_NAME: usize = 16;

/// Somebody who has a profile
pub struct Player<'a> {
    pub name: &'a [u8],
    pub key: &'a Key,
    /// The file of the picture, without its extension, and the number of the colour behind it
    pub avatar: &'a [u8],
    pub color: u8,
}

/// The best one that counts
pub struct Run {
    pub score: i64,
    pub seconds: i64,
    pub finished: bool,
}

/// Asks for the best scores. With a player, also for their place, and gives their best run.
pub fn question(challenge: &[u8], player: Option<&Player>, run: Option<&Run>) -> Vec<u8> {
    let mut json = Writer::new(None);
    json.open(b'{');
    json.key(b"challenge");
    json.text(challenge);
    if let Some(player) = player {
        json.key(b"name");
        json.text(&player_name(player.name, LONGEST_NAME));
        json.key(b"player");
        json.open(b'{');
        json.key(b"token");
        json.text(&player.key.token());
        json.key(b"avatar");
        json.text(player.avatar);
        json.key(b"color");
        json.plain(player.color);
        json.close(b'}');
        // without points there is nothing to rank
        if let Some(run) = run.filter(|run| run.score > 0) {
            json.key(b"run");
            json.open(b'{');
            json.key(b"score");
            json.plain(run.score);
            json.key(b"seconds");
            json.plain(run.seconds.max(1));
            json.key(b"finished");
            json.plain(run.finished);
            json.close(b'}');
        }
    }
    json.close(b'}');
    json.as_text().to_vec()
}

#[derive(Debug, PartialEq, Eq)]
pub struct Line {
    pub name: Vec<u8>,
    pub score: i64,
    pub finished: bool,
}

#[derive(Debug, PartialEq, Eq)]
pub struct Ranking {
    /// The best one first
    pub players: Vec<Line>,
    /// The place of who asks, from 1, and their score. None when the server does not have any
    pub own: Option<(u32, i64)>,
}

/// None when it is not an answer of the server
pub fn ranking(answer: &[u8]) -> Option<Ranking> {
    let json = Json::parse(answer).ok()?;
    let answer = View::root(&json);
    let players = answer.get("players");
    if !players.is_array() {
        return None;
    }
    let line = |player: View| {
        Some(Line {
            name: player_name(player.field("name"), LONGEST_NAME),
            score: player.get("score").integer()?,
            finished: player.get("finished").is_true(),
        })
    };
    let you = answer.get("you");
    let own = you.get("place").integer().zip(you.get("score").integer());
    Some(Ranking {
        players: players.items().filter_map(line).collect(),
        own,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn questions() {
        let text = |text: Vec<u8>| String::from_utf8(text).unwrap();
        let run = |score| Run {
            score,
            seconds: 62,
            finished: false,
        };
        // without a profile, the run stays here
        assert_eq!(
            text(question(b"a", None, Some(&run(5)))),
            r#"{"challenge":"a"}"#
        );
        let key = Key::read(b"0123-4567-89ab-cdef-ghjk").unwrap();
        let player = Player {
            name: b"Ken\n",
            key: &key,
            avatar: b"cat",
            color: 2,
        };
        let sent = text(question(b"a", Some(&player), Some(&run(5))));
        assert!(sent.contains(r#""name":"Ken""#) && sent.contains(&text(key.token())));
        assert!(sent.ends_with(r#""run":{"score":5,"seconds":62,"finished":false}}"#));
        assert!(!text(question(b"a", Some(&player), Some(&run(0)))).contains("run"));
    }

    #[test]
    fn rankings() {
        let answer = br#"{"count":2,"players":[{"name":"Ken\n","avatar":"cat","color":2,"score":9,"seconds":5,"finished":true},{"name":"x"}],
            "you":{"place":1,"score":9}}"#;
        let read = ranking(answer).unwrap();
        assert_eq!(read.own, Some((1, 9)));
        assert_eq!(
            read.players,
            [Line {
                name: b"Ken".to_vec(),
                score: 9,
                finished: true
            }]
        );
        assert_eq!(ranking(br#"{"players":[]}"#).unwrap().own, None);
        assert!(ranking(b"{}").is_none() && ranking(b"<html>").is_none());
    }
}
