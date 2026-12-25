//! The table of the players, in the `SQLite` of the Durable Object. The rules are in `versus_rules::players`.

use serde::Deserialize;
use std::cell::{Cell, RefCell};
use versus_rules::players::{day, Identity, Newcomers, Token, LIFE};
use versus_rules::Time;
use worker::{Result, SqlStorage};

/// `day` is the one of the last visit. Without a rowid, a player is one written row, not two.
const TABLE: &str = "CREATE TABLE IF NOT EXISTS players (
    code TEXT PRIMARY KEY, token TEXT NOT NULL, name TEXT NOT NULL,
    avatar TEXT NOT NULL, color INTEGER NOT NULL, day INTEGER NOT NULL
) WITHOUT ROWID";

#[derive(Deserialize)]
struct Count {
    count: u32,
}

#[derive(Deserialize)]
struct Row {
    token: String,
    name: String,
    avatar: String,
    color: u8,
    day: u32,
}

/// The friend codes of the keys that were replaced: a stolen key is worth nothing anymore, not even a new player with the code
/// that the friends know
const RETIRED: &str = "CREATE TABLE IF NOT EXISTS retired (
    code TEXT PRIMARY KEY, day INTEGER NOT NULL
) WITHOUT ROWID";

pub struct Register {
    sql: SqlStorage,
    newcomers: RefCell<Newcomers>,
    /// When the players who do not come anymore were removed
    cleaned: Cell<u32>,
}

impl Register {
    pub fn open(sql: SqlStorage) -> Result<Self> {
        sql.exec(TABLE, None)?;
        sql.exec(RETIRED, None)?;
        Ok(Self {
            sql,
            newcomers: RefCell::default(),
            cleaned: Cell::new(0),
        })
    }

    /// Writes a player, only when something changed: the host counts the written rows. `home` is a sum of the address. False
    /// when this player is not in the table.
    pub fn visit(&self, player: &Identity, name: &str, home: &str, now: Time) -> Result<bool> {
        let today = day(now);
        self.clean(today)?;
        let (code, token) = (player.token.friend_code(), player.token.sum());
        match self.find(&code)? {
            None if self.is_retired(&code)? || !self.newcomers.borrow_mut().enter(home, now) => {
                return Ok(false)
            }
            // two keys with the same friend code: the first one keeps it
            Some(row) if row.token != token => return Ok(false),
            Some(row)
                if (row.name.as_str(), row.avatar.as_str(), row.color, row.day)
                    == (name, player.avatar.as_str(), player.color, today) =>
            {
                return Ok(true)
            }
            _ => (),
        }
        self.sql.exec(
            "INSERT INTO players (code, token, name, avatar, color, day) VALUES (?, ?, ?, ?, ?, ?)
             ON CONFLICT (code) DO UPDATE SET name = excluded.name, avatar = excluded.avatar,
             color = excluded.color, day = excluded.day",
            vec![
                code.into(),
                token.into(),
                name.into(),
                player.avatar.as_str().into(),
                i32::from(player.color).into(),
                i64::from(today).into(),
            ],
        )?;
        Ok(true)
    }

    /// The friend code of a player who is in the table
    pub fn code(&self, token: &Token) -> Result<Option<String>> {
        let code = token.friend_code();
        let row = self.find(&code)?;
        Ok(row.filter(|row| row.token == token.sum()).map(|_| code))
    }

    /// Puts a player on another key. Gives the old friend code and the new one, or none when there is nothing to move: the
    /// player was never written, or this was done already and ES did not get the answer.
    pub fn replace(&self, old: &Token, new: &Token, now: Time) -> Result<Option<[String; 2]>> {
        let next = new.friend_code();
        let Some(code) = self.code(old)? else {
            return Ok(None);
        };
        if self.find(&next)?.is_some() || self.is_retired(&next)? {
            return Ok(None);
        }
        self.sql.exec(
            "UPDATE players SET code = ?, token = ? WHERE code = ?",
            vec![next.as_str().into(), new.sum().into(), code.as_str().into()],
        )?;
        self.sql.exec(
            "INSERT OR REPLACE INTO retired (code, day) VALUES (?, ?)",
            vec![code.as_str().into(), i64::from(day(now)).into()],
        )?;
        Ok(Some([code, next]))
    }

    fn is_retired(&self, code: &str) -> Result<bool> {
        let rows = self.sql.exec(
            "SELECT COUNT(*) AS count FROM retired WHERE code = ?",
            vec![code.into()],
        )?;
        Ok(rows
            .to_array::<Count>()?
            .pop()
            .is_some_and(|row| row.count > 0))
    }

    /// The player asked for it. Says nothing about whether they were known.
    pub fn forget(&self, token: &Token) -> Result<()> {
        self.sql.exec(
            "DELETE FROM players WHERE code = ? AND token = ?",
            vec![token.friend_code().into(), token.sum().into()],
        )?;
        Ok(())
    }

    fn find(&self, code: &str) -> Result<Option<Row>> {
        let rows = self.sql.exec(
            "SELECT token, name, avatar, color, day FROM players WHERE code = ?",
            vec![code.into()],
        )?;
        Ok(rows.to_array::<Row>()?.pop())
    }

    /// Once a day at most, as it reads the whole table
    fn clean(&self, today: u32) -> Result<()> {
        if self.cleaned.replace(today) == today {
            return Ok(());
        }
        let oldest = i64::from(today.saturating_sub(LIFE));
        for query in [
            "DELETE FROM players WHERE day < ?",
            "DELETE FROM retired WHERE day < ?",
        ] {
            self.sql.exec(query, vec![oldest.into()])?;
        }
        Ok(())
    }
}
