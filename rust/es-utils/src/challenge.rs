//! The definition of a challenge: a game, when it can be played, and where its score is in the memory.
//!
//! It can come from the network, so it only has data: nothing of it is ever run.

use crate::challenge_memory::{Cell, Condition};
use crate::challenge_run::Goal;
use crate::json::Json;
use crate::json_view::View;

/// The version of the definitions that this code knows
const FORMAT: i32 = 1;

/// A condition that the game must meet, or the run does not count
#[derive(Clone, Debug, PartialEq)]
pub struct Requirement {
    pub condition: Condition,
    /// What the player is told
    pub message: Vec<u8>,
}

/// Where to read what happens in the game
#[derive(Clone, Debug, PartialEq)]
pub struct Rules {
    pub score: Cell,
    /// All true only while someone plays, not in the demo
    pub playing: Vec<Condition>,
    pub finished: Option<Condition>,
    /// True once the player continued, for the games where the score does not go back to 0
    pub continued: Option<Condition>,
    pub requires: Vec<Requirement>,
    /// How long `playing` can be false before the run is over: some games clear it at each death
    pub gap: f64,
    pub goal: Goal,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Challenge {
    /// Only letters, digits, `-` and `_`: it is a part of web addresses
    pub id: Vec<u8>,
    pub name: Vec<u8>,
    pub description: Vec<u8>,
    /// The kind of game, for the filters: `fight`, `race`, `action`, or nothing
    pub genre: Vec<u8>,
    pub system: Vec<u8>,
    /// The libretro core: the addresses are only right with it
    pub core: Vec<u8>,
    /// The names of the files of the game, without extension
    pub games: Vec<Vec<u8>>,
    /// The MD5 of the files that can be played, or nothing when any can
    pub hashes: Vec<Vec<u8>>,
    /// The first and the last day, as 2026-12-31, or nothing
    pub start: Vec<u8>,
    pub end: Vec<u8>,
    /// The options of the core that everybody plays with
    pub options: Vec<(Vec<u8>, Vec<u8>)>,
    pub rules: Rules,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Period {
    /// Days left after today, when there is an end
    Running(Option<i64>),
    /// Days before it starts
    Coming(i64),
    Over,
}

type Read<T> = Result<T, String>;

pub(crate) fn is_name(text: &[u8]) -> bool {
    let valid = |byte: &u8| byte.is_ascii_alphanumeric() || matches!(byte, b'-' | b'_');
    (1..=64).contains(&text.len()) && text.iter().all(valid)
}

/// What can be written between the quotes of a file of RetroArch
fn is_option(text: &[u8]) -> bool {
    !text.is_empty() && !text.iter().any(|byte| matches!(byte, b'"' | 0..=31))
}

/// The number of days between 1970 and this date
pub(crate) fn day_number(date: &[u8]) -> Option<i64> {
    let date = std::str::from_utf8(date).ok()?;
    let mut parts = date.split('-').map(|part| {
        let digits = part.bytes().all(|byte| byte.is_ascii_digit());
        part.parse::<i64>().ok().filter(|_| digits)
    });
    let (year, month, day) = (parts.next()??, parts.next()??, parts.next()??);
    let valid = date.len() == 10
        && parts.next().is_none()
        && (1..=12).contains(&month)
        && (1..=31).contains(&day);
    // years that start in March, so that February is the last month
    let (year, month) = if month > 2 {
        (year, month - 3)
    } else {
        (year - 1, month + 9)
    };
    let days = year * 365 + year.div_euclid(4) - year.div_euclid(100) + year.div_euclid(400);
    valid.then_some(days + (month * 153 + 2) / 5 + day - 1 - 719_468)
}

pub(crate) fn texts(list: View) -> Vec<Vec<u8>> {
    let texts = list.items().map(|text| text.text().to_vec());
    texts.filter(|text| !text.is_empty()).collect()
}

fn date(root: View, name: &str) -> Read<Vec<u8>> {
    let date = root.field(name);
    if root.get(name).exists() && day_number(date).is_none() {
        return Err(format!("\"{name}\" is not a date such as 2026-12-31"));
    }
    Ok(date.to_vec())
}

/// One condition, or a list of them
pub fn conditions(root: View, name: &str) -> Read<Vec<Condition>> {
    let given = root.get(name);
    let list: Vec<View> = if given.is_array() {
        given.items().collect()
    } else {
        vec![given]
    };
    if !given.exists() || list.is_empty() {
        return Err(format!("\"{name}\" is missing"));
    }
    let read = |one| Condition::read(one).map_err(|why| format!("\"{name}\": {why}"));
    list.into_iter().map(read).collect()
}

fn rules(root: View) -> Read<Rules> {
    let optional = |name: &str| {
        let condition = root.get(name);
        let read =
            |condition| Condition::read(condition).map_err(|why| format!("\"{name}\": {why}"));
        condition.exists().then(|| read(condition)).transpose()
    };
    let requires = root.get("requires").items().map(|requirement| {
        Ok(Requirement {
            condition: Condition::read(requirement)
                .map_err(|why| format!("\"requires\": {why}"))?,
            message: requirement.field("message").to_vec(),
        })
    });
    let gap: Option<u32> = root.get("gapSeconds").integer();
    let goal = match root.field("goal") {
        b"time" if !root.get("finished").exists() => {
            return Err("a best time needs \"finished\"".into())
        }
        b"time" => Goal::Fastest,
        b"score" | b"" if root.get("scoreCanFall").is_true() => Goal::Last,
        b"score" | b"" => Goal::Highest,
        _ => return Err("\"goal\" is not score or time".into()),
    };
    Ok(Rules {
        score: Cell::read(root.get("score")).map_err(|why| format!("\"score\": {why}"))?,
        playing: conditions(root, "playing")?,
        finished: optional("finished")?,
        continued: optional("continued")?,
        requires: requires.collect::<Read<_>>()?,
        gap: f64::from(gap.unwrap_or(1).clamp(1, 60)),
        goal,
    })
}

fn challenge(root: View) -> Read<Challenge> {
    if root.get("format").integer() != Some(FORMAT) {
        return Err(format!(
            "its format is not {FORMAT}: ES may be too old for it"
        ));
    }
    let name = |name: &str| {
        let text = root.field(name);
        let wrong = || format!("\"{name}\" must only have letters, digits, - and _");
        is_name(text).then(|| text.to_vec()).ok_or_else(wrong)
    };
    let id = name("id")?;
    let title = root.field("name");
    let options = root.get("options").fields();
    let options: Vec<_> = options
        .map(|option| (option.name().to_vec(), option.text().to_vec()))
        .collect();
    if !options
        .iter()
        .all(|(key, value)| is_option(key) && is_option(value))
    {
        return Err("\"options\" must be texts without quotes".into());
    }
    let challenge = Challenge {
        name: if title.is_empty() {
            id.clone()
        } else {
            title.to_vec()
        },
        id,
        description: root.field("description").to_vec(),
        genre: root.field("genre").to_vec(),
        system: name("system")?,
        core: name("core")?,
        games: texts(root.get("games")),
        hashes: texts(root.get("md5"))
            .iter()
            .map(|hash| hash.to_ascii_lowercase())
            .collect(),
        start: date(root, "start")?,
        end: date(root, "end")?,
        options,
        rules: rules(root)?,
    };
    if challenge.games.is_empty() {
        return Err("\"games\" is empty".into());
    }
    Ok(challenge)
}

/// Reads one definition, or the list `challenges` of a server. A wrong one gives why, and the others are kept.
pub fn read(json: &[u8]) -> Vec<Read<Challenge>> {
    let json = match Json::parse(json) {
        Ok(json) => json,
        Err(why) => return vec![Err(why.into())],
    };
    let root = View::root(&json);
    let list = root.get("challenges");
    let named = |one: View| {
        challenge(one).map_err(|why| format!("{}: {why}", String::from_utf8_lossy(one.field("id"))))
    };
    if list.is_array() {
        list.items().map(named).collect()
    } else {
        vec![named(root)]
    }
}

impl Challenge {
    /// `today` is a number of days since 1970. The last day is included.
    pub fn period(&self, today: i64) -> Period {
        match (day_number(&self.start), day_number(&self.end)) {
            (Some(start), _) if today < start => Period::Coming(start - today),
            (_, Some(end)) if today > end => Period::Over,
            (_, end) => Period::Running(end.map(|end| end - today)),
        }
    }
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;

    pub const DEFINITION: &str = r#"{"format":1,"id":"tap","name":"Tap","system":"gb","core":"gambatte",
        "games":["Tap"],"md5":["ABCD"],"start":"2026-12-20","end":"2026-12-31","options":{"a":"b"},
        "score":{"address":"c0a0","length":3,"format":"bcd","endian":"little"},
        "playing":{"address":"c0a5","value":1},"requires":[{"address":"c0a6","value":0,"message":"Easy only"}]}"#;

    fn error(definition: &str) -> String {
        read(definition.as_bytes()).remove(0).unwrap_err()
    }

    #[test]
    fn a_definition() {
        let challenge = read(DEFINITION.as_bytes()).remove(0).unwrap();
        assert_eq!(challenge.hashes, [b"abcd"]);
        assert_eq!(challenge.options, [(b"a".to_vec(), b"b".to_vec())]);
        assert_eq!(challenge.rules.requires[0].message, b"Easy only");
        assert_eq!(challenge.rules.gap, 1.0);
        assert_eq!(challenge.rules.finished, None);
        assert_eq!(challenge.rules.goal, Goal::Highest);
    }

    #[test]
    fn a_best_time() {
        let timed = DEFINITION.replacen(r#""playing""#, r#""goal":"time","playing""#, 1);
        assert!(error(&timed).contains("\"finished\""));
        let end = r#""finished":{"address":"c0a8","value":5},"playing""#;
        let timed = timed.replacen(r#""playing""#, end, 1);
        let rules = read(timed.as_bytes()).remove(0).unwrap().rules;
        assert_eq!(rules.goal, Goal::Fastest);
        assert!(error(&timed.replacen("\"time\"", "\"luck\"", 1)).contains("\"goal\""));
    }

    #[test]
    fn several_conditions_to_play() {
        let one = r#"{"address":"c0a5","value":1}"#;
        let two = format!(r#"[{one},{{"address":"c0a7","not":0}}],"scoreCanFall":true"#);
        let rules = read(DEFINITION.replacen(one, &two, 1).as_bytes()).remove(0);
        let rules = rules.unwrap().rules;
        assert_eq!(rules.playing.len(), 2);
        assert!(rules.playing[1].except && rules.goal == Goal::Last);
        for wrong in ["[]", r#"[{"value":1}]"#] {
            assert!(error(&DEFINITION.replacen(one, wrong, 1)).contains("\"playing\""));
        }
    }

    #[test]
    fn a_list_keeps_what_is_right() {
        let list = format!(r#"{{"challenges":[{DEFINITION},{{"id":"x"}},null]}}"#);
        let list = read(list.as_bytes());
        assert_eq!(
            list.iter().map(Result::is_ok).collect::<Vec<_>>(),
            [true, false, false]
        );
        assert!(list[1].as_ref().unwrap_err().starts_with("x: "));
        assert!(read(br#"{"challenges":[]}"#).is_empty());
    }

    #[test]
    fn wrong_definitions() {
        for (right, wrong, why) in [
            (r#""format":1"#, r#""format":2"#, "format"),
            (r#""id":"tap""#, r#""id":"../tap""#, "\"id\""),
            (r#""core":"gambatte""#, r#""core":"a b""#, "\"core\""),
            (r#"["Tap"]"#, "[]", "\"games\""),
            (r#"{"a":"b"}"#, r#"{"a":"b\"\nc = \"d"}"#, "\"options\""),
            ("2026-12-31", "2026-13-31", "\"end\""),
            (r#""playing""#, r#""other""#, "\"playing\""),
            (r#""address":"c0a0""#, r#""address":"score""#, "\"score\""),
        ] {
            let definition = DEFINITION.replacen(right, wrong, 1);
            assert_ne!(definition, DEFINITION);
            assert!(error(&definition).contains(why), "{}", error(&definition));
        }
        assert!(!error("<html>").is_empty());
    }

    #[test]
    fn periods() {
        let mut challenge = read(DEFINITION.as_bytes()).remove(0).unwrap();
        let on = |today: &str| challenge.period(day_number(today.as_bytes()).unwrap());
        assert_eq!(on("2026-12-18"), Period::Coming(2));
        assert_eq!(on("2026-12-20"), Period::Running(Some(11)));
        assert_eq!(on("2026-12-31"), Period::Running(Some(0)));
        assert_eq!(on("2027-01-01"), Period::Over);
        challenge.end.clear();
        assert_eq!(
            challenge.period(day_number(b"2036-02-29").unwrap()),
            Period::Running(None)
        );
    }

    #[test]
    fn days() {
        assert_eq!(day_number(b"1970-01-01"), Some(0));
        assert_eq!(day_number(b"2000-02-29"), Some(11_016));
        assert_eq!(day_number(b"2026-12-23"), Some(20_810));
        for wrong in [
            "",
            "2026",
            "2026-1-1",
            "2026-00-10",
            "+026-01-01",
            "2026-01-01-",
            "2026-01-32",
        ] {
            assert_eq!(day_number(wrong.as_bytes()), None, "{wrong}");
        }
    }
}
