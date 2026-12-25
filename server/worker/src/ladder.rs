//! The rankings, in the `SQLite` of the Durable Object. The rules are in `versus_rules::rating` and `versus_rules::session`.

use serde::{Deserialize, Serialize};
use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use versus_rules::players::{day, LIFE};
use versus_rules::rating::{trust, weight, Rating, Result as Played, PLACED};
use versus_rules::session::{Pair, Verdict};
use versus_rules::Time;
use worker::{Result, SqlStorage};

/// `meetings` counts the matches of two players today, and `disputes` who did not see the same result: nothing says what
/// was played. `low` and `high` are the two friend codes in the order of the alphabet.
const TABLES: [&str; 3] = [
    "CREATE TABLE IF NOT EXISTS ratings (
        game TEXT NOT NULL, code TEXT NOT NULL, rating REAL NOT NULL, deviation REAL NOT NULL, volatility REAL NOT NULL,
        won INTEGER NOT NULL, lost INTEGER NOT NULL, drawn INTEGER NOT NULL, day INTEGER NOT NULL,
        PRIMARY KEY (game, code)
    ) WITHOUT ROWID",
    "CREATE TABLE IF NOT EXISTS meetings (
        low TEXT NOT NULL, high TEXT NOT NULL, day INTEGER NOT NULL, count INTEGER NOT NULL,
        PRIMARY KEY (low, high)
    ) WITHOUT ROWID",
    "CREATE TABLE IF NOT EXISTS disputes (
        code TEXT NOT NULL, opponent TEXT NOT NULL, day INTEGER NOT NULL, PRIMARY KEY (code, opponent)
    ) WITHOUT ROWID",
];

/// Somebody who disagrees with so many different players in `MEMORY` days does not play for the ranking anymore
const MOST_DISPUTES: u32 = 5;
const MEMORY: u32 = 30;

const SHOWN: usize = 100;
/// The whole ranking of a game is read once in this time
const FRESH: Time = 60_000;

#[derive(Clone, Deserialize, Serialize)]
struct Line {
    #[serde(skip_serializing)]
    code: String,
    name: String,
    avatar: String,
    color: u8,
    rating: f64,
    won: u32,
    lost: u32,
    drawn: u32,
}

#[derive(Serialize)]
struct Own {
    /// From 1, or none before enough matches
    #[serde(skip_serializing_if = "Option::is_none")]
    place: Option<usize>,
    rating: f64,
    won: u32,
    lost: u32,
    drawn: u32,
    /// How many more matches before a place
    missing: u32,
}

#[derive(Serialize)]
pub struct Ranking {
    players: Vec<Line>,
    #[serde(skip_serializing_if = "Option::is_none")]
    you: Option<Own>,
}

/// What the web page shows of a game
#[derive(Serialize)]
pub struct Best {
    count: usize,
    players: Vec<Line>,
}

#[derive(Deserialize)]
struct Count {
    count: u32,
}

pub struct Ladder {
    sql: SqlStorage,
    read: RefCell<HashMap<String, (Time, Vec<Line>)>>,
    cleaned: Cell<u32>,
}

fn in_order<'a>(a: &'a str, b: &'a str) -> (&'a str, &'a str) {
    if a < b {
        (a, b)
    } else {
        (b, a)
    }
}

impl Ladder {
    pub fn open(sql: SqlStorage) -> Result<Self> {
        for table in TABLES {
            sql.exec(table, None)?;
        }
        Ok(Self {
            sql,
            read: RefCell::default(),
            cleaned: Cell::new(0),
        })
    }

    /// Writes what was judged. Gives the new rating of each player and its change, when the match counts.
    pub fn write(
        &self,
        pair: &Pair,
        verdict: Verdict,
        now: Time,
    ) -> Result<Option<[(f64, f64); 2]>> {
        let today = day(now);
        self.clean(today)?;
        let [a, b] = &pair.codes;
        let Verdict::Counts(result) = verdict else {
            self.dispute(a, b, today)?;
            self.dispute(b, a, today)?;
            return Ok(None);
        };
        if self.is_suspended(a, today)? || self.is_suspended(b, today)? {
            return Ok(None);
        }
        let weight = weight(self.meet(a, b, today)?);
        if weight == 0.0 {
            return Ok(None);
        }
        let new = || Rating::new(today);
        let first = self.rating(&pair.game, a)?.unwrap_or_else(new);
        let second = self.rating(&pair.game, b)?.unwrap_or_else(new);
        let after = |own: &Rating, other: &Rating, result: Played| {
            let weight = weight * trust(own.played(), other.played());
            own.after(other, result, weight, today)
        };
        let next = [
            after(&first, &second, result),
            after(&second, &first, result.other_side()),
        ];
        self.put(&pair.game, a, &next[0])?;
        self.put(&pair.game, b, &next[1])?;
        Ok(Some([
            (next[0].rating, next[0].rating - first.rating),
            (next[1].rating, next[1].rating - second.rating),
        ]))
    }

    /// The best players of a game, and the one who asks
    pub fn ranking(&self, game: &str, own: Option<&str>, now: Time) -> Result<Ranking> {
        let mut read = self.read.borrow_mut();
        read.retain(|_, (when, _)| now.saturating_sub(*when) < FRESH);
        let lines = match read.get(game) {
            Some((_, lines)) => lines,
            None => {
                let lines = self.lines(game)?;
                // the name of a game that nobody plays can be anything
                if lines.is_empty() {
                    &Vec::new()
                } else {
                    &read.entry(game.to_owned()).or_insert((now, lines)).1
                }
            }
        };
        let you = match own {
            Some(code) => self.rating(game, code)?.map(|rating| Own {
                place: lines
                    .iter()
                    .position(|line| line.code == code)
                    .map(|place| place + 1),
                rating: rating.rating,
                missing: PLACED.saturating_sub(rating.played()),
                won: rating.won,
                lost: rating.lost,
                drawn: rating.drawn,
            }),
            None => None,
        };
        Ok(Ranking {
            players: lines.iter().take(SHOWN).cloned().collect(),
            you,
        })
    }

    pub fn best(&self, game: &str, now: Time) -> Result<Best> {
        let players = self.ranking(game, None, now)?.players;
        let read = self.read.borrow();
        Ok(Best {
            count: read.get(game).map_or(0, |(_, lines)| lines.len()),
            players,
        })
    }

    /// How many matches of this player counted, for all the games
    pub fn matches(&self, code: &str) -> Result<u32> {
        let rows = self.sql.exec(
            "SELECT COALESCE(SUM(won + lost + drawn), 0) AS count FROM ratings WHERE code = ?",
            vec![code.into()],
        )?;
        Ok(rows.to_array::<Count>()?.pop().map_or(0, |row| row.count))
    }

    /// The same player with another friend code. The suspensions follow.
    pub fn rename(&self, old: &str, new: &str) -> Result<()> {
        self.read.borrow_mut().clear();
        for query in [
            "UPDATE ratings SET code = ? WHERE code = ?",
            "UPDATE disputes SET code = ? WHERE code = ?",
            "UPDATE disputes SET opponent = ? WHERE opponent = ?",
        ] {
            self.sql.exec(query, vec![new.into(), old.into()])?;
        }
        // the two codes of a row stay in the order of the alphabet
        self.sql.exec(
            "UPDATE meetings SET
             low = min(?1, CASE low WHEN ?2 THEN high ELSE low END),
             high = max(?1, CASE low WHEN ?2 THEN high ELSE low END)
             WHERE low = ?2 OR high = ?2",
            vec![new.into(), old.into()],
        )?;
        Ok(())
    }

    pub fn forget(&self, code: &str) -> Result<()> {
        self.read.borrow_mut().clear();
        self.sql
            .exec("DELETE FROM ratings WHERE code = ?", vec![code.into()])?;
        for query in [
            "DELETE FROM meetings WHERE low = ? OR high = ?",
            "DELETE FROM disputes WHERE code = ? OR opponent = ?",
        ] {
            self.sql.exec(query, vec![code.into(), code.into()])?;
        }
        Ok(())
    }

    fn lines(&self, game: &str) -> Result<Vec<Line>> {
        let rows = self.sql.exec(
            "SELECT r.code, p.name, p.avatar, p.color, r.rating, r.won, r.lost, r.drawn
             FROM ratings r JOIN players p ON p.code = r.code
             WHERE r.game = ? AND r.won + r.lost + r.drawn >= ? ORDER BY r.rating DESC, r.code",
            vec![game.into(), i64::from(PLACED).into()],
        )?;
        rows.to_array()
    }

    fn rating(&self, game: &str, code: &str) -> Result<Option<Rating>> {
        let rows = self.sql.exec(
            "SELECT rating, deviation, volatility, won, lost, drawn, day FROM ratings WHERE game = ? AND code = ?",
            vec![game.into(), code.into()],
        )?;
        Ok(rows.to_array()?.pop())
    }

    fn put(&self, game: &str, code: &str, rating: &Rating) -> Result<()> {
        self.sql.exec(
            "INSERT OR REPLACE INTO ratings (game, code, rating, deviation, volatility, won, lost, drawn, day)
             VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
            vec![
                game.into(),
                code.into(),
                rating.rating.into(),
                rating.deviation.into(),
                rating.volatility.into(),
                i64::from(rating.won).into(),
                i64::from(rating.lost).into(),
                i64::from(rating.drawn).into(),
                i64::from(rating.day).into(),
            ],
        )?;
        Ok(())
    }

    /// How many times these two played today before this match
    fn meet(&self, a: &str, b: &str, today: u32) -> Result<u32> {
        let (low, high) = in_order(a, b);
        let rows = self.sql.exec(
            "SELECT count FROM meetings WHERE low = ? AND high = ? AND day = ?",
            vec![low.into(), high.into(), i64::from(today).into()],
        )?;
        let count = rows.to_array::<Count>()?.pop().map_or(0, |row| row.count);
        self.sql.exec(
            "INSERT OR REPLACE INTO meetings (low, high, day, count) VALUES (?, ?, ?, ?)",
            vec![
                low.into(),
                high.into(),
                i64::from(today).into(),
                i64::from(count + 1).into(),
            ],
        )?;
        Ok(count)
    }

    fn dispute(&self, code: &str, opponent: &str, today: u32) -> Result<()> {
        self.sql.exec(
            "INSERT OR REPLACE INTO disputes (code, opponent, day) VALUES (?, ?, ?)",
            vec![code.into(), opponent.into(), i64::from(today).into()],
        )?;
        Ok(())
    }

    fn is_suspended(&self, code: &str, today: u32) -> Result<bool> {
        let rows = self.sql.exec(
            "SELECT COUNT(*) AS count FROM disputes WHERE code = ? AND day >= ?",
            vec![code.into(), i64::from(today.saturating_sub(MEMORY)).into()],
        )?;
        let count = rows.to_array::<Count>()?.pop().map_or(0, |row| row.count);
        Ok(count >= MOST_DISPUTES)
    }

    /// Once a day at most, as it reads the whole tables
    fn clean(&self, today: u32) -> Result<()> {
        if self.cleaned.replace(today) == today {
            return Ok(());
        }
        for (query, days) in [
            ("DELETE FROM meetings WHERE day < ?", 0),
            ("DELETE FROM disputes WHERE day < ?", MEMORY),
            ("DELETE FROM ratings WHERE day < ?", LIFE),
        ] {
            let oldest = i64::from(today.saturating_sub(days));
            self.sql.exec(query, vec![oldest.into()])?;
        }
        Ok(())
    }
}
