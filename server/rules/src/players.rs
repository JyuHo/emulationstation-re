//! Who the players are: what is kept about each one, and how they prove it. A player has no password: their computer
//! makes a secret key and only sends a sum of it, the token. The server keeps a sum of the token, so that who reads the
//! database cannot play in the place of anybody.

use crate::{is_word, Time};
use serde::Deserialize;
use sha2::{Digest, Sha256};
use std::collections::HashMap;
use std::fmt::Write;

const DAY: Time = 24 * 60 * 60 * 1000;
/// A player who does not come for a year is removed
pub const LIFE: u32 = 365;

/// Homes with several players exist, but not with more new ones each day
const MOST_NEW_PER_ADDRESS: u32 = 10;
/// Beyond, nobody new is written until tomorrow: an attack must not use all that the host allows in a day
const MOST_NEW: u32 = 10_000;

const LONGEST_AVATAR: usize = 16;
const COLORS: u8 = 32;
const LETTERS: &[u8; 32] = crate::LETTERS;

/// How a player looks. The pictures are in ES, which shows a shadow for the ones it does not know.
#[derive(Clone, Debug, Deserialize, PartialEq, Eq, serde::Serialize)]
pub struct Face {
    pub avatar: String,
    pub color: u8,
}

/// What ES says about its player
#[derive(Clone, Debug, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Identity {
    pub token: Token,
    pub avatar: String,
    pub color: u8,
}

/// 64 hexadecimal digits. Never written, nor given to anybody.
#[derive(Clone, Deserialize)]
#[serde(try_from = "String")]
pub struct Token(String);

impl TryFrom<String> for Token {
    type Error = &'static str;

    fn try_from(text: String) -> Result<Self, Self::Error> {
        let right = |byte: u8| byte.is_ascii_digit() || (b'a'..=b'f').contains(&byte);
        if text.len() == 64 && text.bytes().all(right) {
            Ok(Self(text))
        } else {
            Err("wrong token")
        }
    }
}

/// A token must not appear in a log
impl std::fmt::Debug for Token {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        f.write_str("Token")
    }
}

impl Token {
    /// What is written to recognise the player
    pub fn sum(&self) -> String {
        let sum = Sha256::digest(&self.0);
        sum.iter().fold(String::new(), |mut text, byte| {
            let _ = write!(text, "{byte:02x}");
            text
        })
    }

    /// `7K3-F9Q-MT4`, as `es_utils::online` makes it. It comes from the token: nobody can ask for the one of somebody else.
    pub fn friend_code(&self) -> String {
        let sum = Sha256::digest(format!("es-online friend code {}", self.0));
        let mut code = String::with_capacity(11);
        for (i, byte) in sum.iter().take(9).enumerate() {
            if i % 3 == 0 && i > 0 {
                code.push('-');
            }
            code.push(char::from(LETTERS[usize::from(*byte) % LETTERS.len()]));
        }
        code
    }
}

impl Identity {
    /// None when ES would not send it
    pub fn face(&self) -> Option<Face> {
        let right = is_word(&self.avatar, LONGEST_AVATAR) && self.color < COLORS;
        right.then(|| Face {
            avatar: self.avatar.clone(),
            color: self.color,
        })
    }
}

/// The number of the day, to know who still comes. The hour is not kept.
pub fn day(now: Time) -> u32 {
    u32::try_from(now / DAY).unwrap_or(u32::MAX)
}

/// How many players were added today, and from where
#[derive(Default)]
pub struct Newcomers {
    day: u32,
    count: u32,
    addresses: HashMap<String, u32>,
}

impl Newcomers {
    /// Whether one more can be written
    pub fn enter(&mut self, address: &str, now: Time) -> bool {
        if self.day != day(now) {
            *self = Self {
                day: day(now),
                ..Self::default()
            };
        }
        let from_there = self.addresses.get(address).copied().unwrap_or(0);
        if self.count >= MOST_NEW || from_there >= MOST_NEW_PER_ADDRESS {
            return false;
        }
        self.count += 1;
        self.addresses.insert(address.to_owned(), from_there + 1);
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use es_utils::online::Key;

    fn token(key: &Key) -> Token {
        String::from_utf8(key.token()).unwrap().try_into().unwrap()
    }

    #[test]
    fn es_and_the_server_make_the_same_friend_code() {
        for _ in 0..50 {
            let key = Key::random().unwrap();
            assert_eq!(token(&key).friend_code().as_bytes(), key.code());
        }
    }

    #[test]
    fn what_is_written_is_not_the_token() {
        let token = token(&Key::random().unwrap());
        assert_eq!(token.sum().len(), 64);
        assert_ne!(token.sum(), token.0);
        assert!(!format!("{token:?}").contains(&token.0));
    }

    #[test]
    fn identities() {
        let read = |token: &str, avatar: &str, color: u8| {
            let text = format!(r#"{{"token": "{token}", "avatar": "{avatar}", "color": {color}}}"#);
            serde_json::from_str::<Identity>(&text).ok()?.face()
        };
        let right = "0a".repeat(32);
        let face = read(&right, "ninja", 3).unwrap();
        assert_eq!((face.avatar.as_str(), face.color), ("ninja", 3));
        assert_eq!(read(&right[1..], "ninja", 3), None);
        assert_eq!(read(&right.to_uppercase(), "ninja", 3), None);
        assert_eq!(read(&right, "../ninja", 3), None);
        assert_eq!(read(&right, "", 3), None);
        assert_eq!(read(&right, "ninja", COLORS), None);
    }

    #[test]
    fn too_many_new_players() {
        let mut newcomers = Newcomers::default();
        for _ in 0..MOST_NEW_PER_ADDRESS {
            assert!(newcomers.enter("home", 0));
        }
        assert!(!newcomers.enter("home", DAY - 1));
        assert!(newcomers.enter("other", 0));
        assert!(newcomers.enter("home", DAY));
        let entered = (0..MOST_NEW).filter(|i| newcomers.enter(&i.to_string(), DAY));
        assert_eq!(entered.count(), MOST_NEW as usize - 1);
    }
}
