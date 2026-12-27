//! Who a player is online: a name that several players can have, and a friend code that only one has.
//!
//! There is no e-mail and no password. The computer of the player makes a secret key, that never leaves it. The server
//! receives a sum of it, the token, and the friend code is a sum of the token: the server makes it as well, so nobody can
//! take the code of somebody else. The same key gives the same player on another computer.

use crate::sha256::Sha256;
use crate::versus_room::{random_letters, read_letters, to_letters};
use std::io;

const KEY: usize = 20;
const CODE: usize = 9;
const SHORTEST_NAME: usize = 3;
const LONGEST_NAME: usize = 12;

/// 100 bits, short enough to be typed on another computer
#[derive(Clone, PartialEq, Eq)]
pub struct Key([u8; KEY]);

impl Key {
    pub fn random() -> io::Result<Self> {
        random_letters().map(Key)
    }

    /// Spaces, dashes and small letters are accepted
    pub fn read(text: &[u8]) -> Option<Self> {
        read_letters(text).map(Key)
    }

    /// `7K3F-9QMT-C0DE-A1B2-X8YZ`
    pub fn text(&self) -> Vec<u8> {
        groups(&self.0, 4)
    }

    /// What proves to the server who asks: 64 hexadecimal digits
    pub fn token(&self) -> Vec<u8> {
        let mut sum = Sha256::new();
        sum.update(b"es-online token ");
        sum.update(&self.0);
        crate::hex(&sum.digest()).into()
    }

    /// The friend code: `7K3-F9Q-MT4`. It has one letter more than the code of a match, so that one is not taken for
    /// the other.
    pub fn code(&self) -> Vec<u8> {
        let mut sum = Sha256::new();
        sum.update(b"es-online friend code ");
        sum.update(&self.token());
        let sum = sum.digest();
        let mut code = [0; CODE];
        code.copy_from_slice(&sum[..CODE]);
        groups(&to_letters(code), 3)
    }
}

fn groups(letters: &[u8], size: usize) -> Vec<u8> {
    letters.chunks(size).collect::<Vec<_>>().join(&b'-')
}

/// The name of a player: letters of any language, digits, `-` and `_`. The rest is left out. None when it is too short.
pub fn name(typed: &[u8]) -> Option<String> {
    let typed = String::from_utf8_lossy(typed);
    let letters = typed
        .chars()
        .filter(|letter| letter.is_alphanumeric() || matches!(letter, '-' | '_'));
    let name: String = letters.take(LONGEST_NAME).collect();
    (name.chars().count() >= SHORTEST_NAME).then_some(name)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keys() {
        let key = Key::random().unwrap();
        assert_eq!(key.text().len(), 24);
        assert!(Key::read(&key.text()) == Some(key.clone()));
        assert!(Key::random().unwrap() != key);
        assert!(Key::read(b"7K3F-9QMT").is_none());
    }

    /// A player would lose their friend code if this changed
    #[test]
    fn the_code_of_a_key_never_changes() {
        let key = Key::read(b"0123-4567-89ab-cdef-ghjk").unwrap();
        assert_eq!(key.code(), b"11M-3PB-E0Z");
    }

    #[test]
    fn names() {
        for (typed, right) in [
            ("  Tomoe ", Some("Tomoe")),
            ("Zoé_2-x", Some("Zoé_2-x")),
            ("a\"b\nc=d", Some("abcd")),
            ("abcdefghijklmnop", Some("abcdefghijkl")),
            ("a b", None),
            ("", None),
        ] {
            assert_eq!(name(typed.as_bytes()).as_deref(), right, "{typed}");
        }
    }
}
