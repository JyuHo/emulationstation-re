//! Comparing texts without regard to case: the order of the games, and the search.

use crate::case::upper_code;
use crate::pinyin;
use crate::unicode::Codes;

/// The characters in uppercase, then zeros. A zero byte ends a text, as in C.
struct Folded<'a>(Codes<'a>);

impl Folded<'_> {
    #[inline]
    fn next(&mut self) -> u32 {
        match self.0.next() {
            None => 0,
            Some(code @ 0..=0x7f) => u32::from((code as u8).to_ascii_uppercase()),
            Some(code) => upper_code(code),
        }
    }
}

/// Negative, zero or positive as `a` comes before `b`, is the same, or comes after. A text comes after
/// its own beginning, then the order is the one of the character codes.
pub fn compare_ignore_case(a: &[u8], b: &[u8]) -> i32 {
    let (mut a, mut b) = (Folded(Codes::new(a)), Folded(Codes::new(b)));
    loop {
        match (a.next(), b.next()) {
            (0, 0) => return 0,
            (0, _) => return -1,
            (_, 0) => return 1,
            (x, y) if x != y => return x as i32 - y as i32, // both have 21 bits at most
            _ => {}
        }
    }
}

pub fn starts_with_ignore_case(text: &[u8], start: &[u8]) -> bool {
    let (mut text, mut start) = (Folded(Codes::new(text)), Folded(Codes::new(start)));
    loop {
        match (text.next(), start.next()) {
            (_, 0) => return true,
            (x, y) if x != y => return false,
            _ => {}
        }
    }
}

/// Only the case of the letters from A to Z is ignored. An empty text contains nothing.
pub fn contains_ignore_case(text: &[u8], what: &[u8]) -> bool {
    let Some((first, rest)) = what.split_first() else {
        return !text.is_empty();
    };
    let Some(last_start) = text.len().checked_sub(what.len()) else {
        return false;
    };
    (0..=last_start).any(|i| {
        text[i].eq_ignore_ascii_case(first)
            && text[i + 1..i + what.len()].eq_ignore_ascii_case(rest)
    })
}

/// Searches the initials `what` in a text that has at least one character out of ASCII: each letter must
/// be one of the initials of a Chinese character, or the character itself in ASCII.
pub fn contains_pinyin(text: &[u8], what: &[u8]) -> bool {
    let mut only_ascii = true;
    let mut letters: Vec<Letter> = Vec::with_capacity(text.len());
    let mut codes = Codes::new(text);
    while let Some(code) = codes.next() {
        letters.push(if code < 0x80 {
            Letter::Byte(codes.last_byte())
        } else {
            only_ascii = false;
            Letter::Initials(pinyin::initials(code).unwrap_or_default())
        });
    }
    if only_ascii {
        return false;
    }
    if what.is_empty() {
        return true;
    }
    letters.windows(what.len()).any(|part| {
        part.iter()
            .zip(what)
            .all(|(letter, byte)| letter.matches(*byte))
    })
}

enum Letter {
    Byte(u8),
    Initials(&'static [u8]),
}

impl Letter {
    fn matches(&self, byte: u8) -> bool {
        match self {
            Letter::Byte(own) => *own != 0 && own.eq_ignore_ascii_case(&byte),
            Letter::Initials(initials) => initials.iter().any(|i| i.eq_ignore_ascii_case(&byte)),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn compare(a: &str, b: &str) -> i32 {
        compare_ignore_case(a.as_bytes(), b.as_bytes())
    }

    #[test]
    fn order() {
        assert_eq!(compare("Zelda", "zELDA"), 0);
        assert_eq!(compare("Pokémon", "POKÉMON"), 0);
        assert_eq!(compare("Tiếng Việt", "TIẾNG VIỆT"), 0);
        assert_eq!(compare("Mario", "Mario 2"), -1);
        assert_eq!(compare("Mario 2", "Mario"), 1);
        assert_eq!(compare("b", "A"), 1);
        assert!(compare("Zelda", "Écran") < 0); // accents come after Z
        assert_eq!(compare("a\0b", "a\0c"), 0);
    }

    #[test]
    fn start() {
        assert!(starts_with_ignore_case("Émile".as_bytes(), "ém".as_bytes()));
        assert!(starts_with_ignore_case(b"abc", b"ABC"));
        assert!(starts_with_ignore_case(b"", b""));
        assert!(!starts_with_ignore_case(b"ab", b"abc"));
    }

    #[test]
    fn search() {
        assert!(contains_ignore_case(b"Super Mario World", b"mario"));
        assert!(!contains_ignore_case(b"Super", b"Superb"));
        assert!(contains_ignore_case(b"a", b""));
        assert!(!contains_ignore_case(b"", b""));
    }

    #[test]
    fn pinyin_search() {
        let title = "三国志 II".as_bytes();
        assert!(contains_pinyin(title, b"sgz"));
        assert!(contains_pinyin(title, b"GZ ii"));
        assert!(!contains_pinyin(title, b"zz"));
        assert!(!contains_pinyin(b"sgz", b"sgz"));
    }
}
