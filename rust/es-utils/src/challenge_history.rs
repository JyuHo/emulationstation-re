//! The runs of the player, in one file for all the challenges, and the ranking that a server gives.

use crate::challenge_run::{Goal, Refusal, Run};
use crate::json::{Json, Value};
use crate::json_view::View;
use crate::replace::{replace, Kind};
use std::hash::{BuildHasher, RandomState};
use std::io::{self, ErrorKind};
use std::path::Path;
use std::time::{SystemTime, UNIX_EPOCH};

#[derive(Clone, Debug, PartialEq)]
pub struct Entry {
    /// A name of its own, so that a server counts it once even if it is sent twice
    pub key: Vec<u8>,
    /// Seconds since 1970
    pub time: i64,
    pub score: i64,
    pub seconds: i64,
    pub finished: bool,
    /// Why it does not count: `continue`, `settings` or nothing
    pub refused: Vec<u8>,
    /// A server has it
    pub sent: bool,
}

/// One line of the ranking of a server
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Rival {
    pub player: Vec<u8>,
    pub score: i64,
    pub finished: bool,
}

pub fn now() -> i64 {
    let time = SystemTime::now().duration_since(UNIX_EPOCH);
    time.map_or(0, |time| i64::try_from(time.as_secs()).unwrap_or(0))
}

/// The file, or an empty one when it is not there. A damaged one is kept under another name.
fn load(path: &Path) -> io::Result<Json> {
    let text = match std::fs::read(path) {
        Ok(text) => text,
        Err(error) if error.kind() == ErrorKind::NotFound => return Ok(Json::new()),
        Err(error) => return Err(error),
    };
    let json = Json::parse(&text).ok();
    if let Some(json) = json.filter(|json| View::root(json).get("runs").is_array()) {
        return Ok(json);
    }
    let mut damaged = path.as_os_str().to_owned();
    damaged.push(".damaged");
    std::fs::rename(path, damaged)?;
    Ok(Json::new())
}

fn save(path: &Path, json: &Json) -> io::Result<()> {
    if let Some(folder) = path.parent() {
        std::fs::create_dir_all(folder)?;
    }
    replace(path, &json.to_text(0, Some(1)), Kind::Usual)
}

/// Adds the runs of a session
pub fn add(path: &Path, challenge: &[u8], runs: &[Run], time: i64) -> io::Result<()> {
    if runs.is_empty() {
        return Ok(());
    }
    let mut json = load(path)?;
    let list = json.get_or_add(0, b"runs");
    if !matches!(json.value(list), Value::Array(_)) {
        json.set(list, Value::Array(Vec::new()));
    }
    let random = RandomState::new();
    for (number, run) in runs.iter().enumerate() {
        let entry = json.push(list);
        let refused = match run.refused {
            Some(Refusal::Continue) => "continue",
            Some(Refusal::Settings(_)) => "settings",
            None => "",
        };
        #[allow(clippy::cast_possible_truncation)] // no run is that long
        let seconds = run.seconds.round() as i64;
        let key = format!("{time:x}-{:016x}", random.hash_one((time, number)));
        for (name, value) in [
            ("challenge", Value::Text(challenge.to_vec())),
            ("key", Value::Text(key.into())),
            ("time", Value::Integer(time)),
            ("score", Value::Integer(run.score)),
            ("seconds", Value::Integer(seconds)),
            ("finished", Value::Bool(run.finished)),
            ("refused", Value::Text(refused.into())),
            ("sent", Value::Bool(false)),
        ] {
            let field = json.get_or_add(entry, name.as_bytes());
            json.set(field, value);
        }
    }
    save(path, &json)
}

/// The runs of a challenge, best first; the ones that do not count are at the end
pub fn entries(path: &Path, challenge: &[u8], goal: Goal) -> Vec<Entry> {
    let json = std::fs::read(path)
        .ok()
        .and_then(|text| Json::parse(&text).ok())
        .unwrap_or_default();
    let runs = View::root(&json).get("runs").items();
    let mut entries: Vec<Entry> = runs
        .filter(|run| run.field("challenge") == challenge)
        .filter_map(|run| {
            Some(Entry {
                key: run.field("key").to_vec(),
                time: run.get("time").integer().unwrap_or(0),
                score: run.get("score").integer()?,
                seconds: run.get("seconds").integer().unwrap_or(0),
                finished: run.get("finished").is_true(),
                refused: run.field("refused").to_vec(),
                sent: run.get("sent").is_true(),
            })
        })
        .collect();
    entries.sort_by_key(|entry| {
        (
            !entry.refused.is_empty(),
            std::cmp::Reverse(goal.worth(entry.score)),
            entry.time,
        )
    });
    entries
}

/// Remembers that a server has this run
pub fn mark_sent(path: &Path, key: &[u8]) -> io::Result<()> {
    let mut json = load(path)?;
    let list = json
        .find(0, b"runs")
        .map_or(Vec::new(), |list| json.children(list).to_vec());
    let is_it = |run: &usize| {
        let found = json.find(*run, b"key");
        found.is_some_and(|found| *json.value(found) == Value::Text(key.to_vec()))
    };
    let Some(run) = list.into_iter().find(is_it) else {
        return Ok(());
    };
    let sent = json.get_or_add(run, b"sent");
    json.set(sent, Value::Bool(true));
    save(path, &json)
}

/// The ranking of a server, best first
pub fn rivals(json: &[u8], goal: Goal) -> Result<Vec<Rival>, &'static str> {
    let json = Json::parse(json)?;
    let scores = View::root(&json).get("scores");
    if !scores.is_array() {
        return Err("there are no scores");
    }
    let rival = |line: View| {
        Some(Rival {
            player: line.field("player").to_vec(),
            score: line.get("score").integer()?,
            finished: line.get("finished").is_true(),
        })
    };
    let mut rivals: Vec<Rival> = scores.items().filter_map(rival).collect();
    rivals.sort_by_key(|rival| std::cmp::Reverse(goal.worth(rival.score)));
    Ok(rivals)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn run(score: i64, refused: Option<Refusal>) -> Run {
        Run {
            score,
            seconds: 61.6,
            finished: score > 50,
            refused,
        }
    }

    /// A folder for one test, removed at the end
    struct Folder(std::path::PathBuf);

    impl Folder {
        fn new(name: &str) -> Self {
            let folder =
                std::env::temp_dir().join(format!("es-challenge-{name}-{}", std::process::id()));
            let _ = std::fs::remove_dir_all(&folder);
            Folder(folder)
        }
        fn file(&self) -> std::path::PathBuf {
            self.0.join("history.json")
        }
    }

    impl Drop for Folder {
        fn drop(&mut self) {
            let _ = std::fs::remove_dir_all(&self.0);
        }
    }

    #[test]
    fn a_history() {
        let folder = Folder::new("history");
        let file = &folder.file();
        assert_eq!(entries(file, b"a", Goal::Highest), []);
        add(
            file,
            b"a",
            &[run(10, None), run(90, Some(Refusal::Continue))],
            1000,
        )
        .unwrap();
        add(file, b"b", &[run(70, None)], 2000).unwrap();
        add(file, b"a", &[run(60, None)], 3000).unwrap();
        add(file, b"a", &[], 4000).unwrap();

        let list = entries(file, b"a", Goal::Highest);
        assert_eq!(
            list.iter().map(|entry| entry.score).collect::<Vec<_>>(),
            [60, 10, 90]
        );
        assert_eq!(
            (list[0].time, list[0].seconds, list[0].finished),
            (3000, 62, true)
        );
        assert_eq!(list[2].refused, b"continue");
        assert!(list[0].key != list[1].key && list[1].key != list[2].key);

        mark_sent(file, &list[1].key).unwrap();
        mark_sent(file, b"unknown").unwrap();
        let sent: Vec<_> = entries(file, b"a", Goal::Highest)
            .iter()
            .map(|entry| entry.sent)
            .collect();
        assert_eq!(sent, [false, true, false]);
        assert_eq!(entries(file, b"b", Goal::Highest).len(), 1);
    }

    #[test]
    fn a_damaged_history_is_kept() {
        let folder = Folder::new("damaged");
        std::fs::create_dir_all(&folder.0).unwrap();
        std::fs::write(folder.file(), "{\"runs\":[{").unwrap();
        assert_eq!(entries(&folder.file(), b"a", Goal::Highest), []);
        add(&folder.file(), b"a", &[run(10, None)], 1).unwrap();
        assert_eq!(entries(&folder.file(), b"a", Goal::Highest).len(), 1);
        assert_eq!(
            std::fs::read(folder.0.join("history.json.damaged")).unwrap(),
            b"{\"runs\":[{"
        );
    }

    #[test]
    fn a_ranking() {
        let json = br#"{"scores":[{"player":"A","score":5},{"player":"B","score":9,"finished":true},{"player":"C"},3]}"#;
        assert!(rivals(json, Goal::Fastest).unwrap()[0].score < 9);
        let list = rivals(json, Goal::Highest).unwrap();
        assert_eq!(list.len(), 2);
        assert_eq!(
            (&list[0].player[..], list[0].score, list[0].finished),
            (&b"B"[..], 9, true)
        );
        assert!(rivals(b"{}", Goal::Highest).is_err() && rivals(b"<html>", Goal::Highest).is_err());
    }
}
