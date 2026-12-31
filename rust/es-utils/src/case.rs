//! Upper and lower case of UTF-8 text.
//!
//! One letter always gives one letter, never a longer one: the text is changed in place. What is not
//! valid UTF-8, as in some old file names, is left alone.

use crate::case_tables::{LOWER_OF, UPPER_OF};

fn find(table: &[(u16, u16)], code: u32) -> Option<u32> {
    let code = u16::try_from(code).ok()?;
    let index = table.binary_search_by_key(&code, |pair| pair.0).ok()?;
    Some(u32::from(table[index].1))
}

/// The lowercase of a code point, or the code point itself.
pub fn lower_code(code: u32) -> u32 {
    find(&LOWER_OF, code).unwrap_or(code)
}

/// The uppercase of a code point, or the code point itself.
pub fn upper_code(code: u32) -> u32 {
    find(&UPPER_OF, code).unwrap_or(code)
}

/// Puts `text` in lowercase and returns its length, which can only get shorter.
pub fn make_lower(text: &mut [u8]) -> usize {
    convert(text, u8::to_ascii_lowercase, lower_code)
}

/// A copy in lowercase
pub fn lower(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    let length = make_lower(&mut text);
    text.truncate(length);
    text
}

/// Puts `text` in uppercase and returns its length, which can only get shorter.
pub fn make_upper(text: &mut [u8]) -> usize {
    convert(text, u8::to_ascii_uppercase, upper_code)
}

/// A copy in uppercase
pub fn upper(text: &[u8]) -> Vec<u8> {
    let mut text = text.to_vec();
    let length = make_upper(&mut text);
    text.truncate(length);
    text
}

fn convert(text: &mut [u8], ascii: impl Fn(&u8) -> u8, code: impl Fn(u32) -> u32) -> usize {
    let (mut read, mut write) = (0, 0);
    while read < text.len() {
        if text[read].is_ascii() {
            text[write] = ascii(&text[read]);
            read += 1;
            write += 1;
            continue;
        }

        let Some(letter) = first_char(&text[read..]) else {
            text[write] = text[read];
            read += 1;
            write += 1;
            continue;
        };

        let size = letter.len_utf8();
        let converted = char::from_u32(code(u32::from(letter)))
            .filter(|new| new.len_utf8() <= size)
            .unwrap_or(letter);
        read += size;
        write += converted.encode_utf8(&mut text[write..read]).len();
    }
    write
}

/// The character `bytes` starts with, if it is valid UTF-8.
fn first_char(bytes: &[u8]) -> Option<char> {
    let size = match bytes[0] {
        0..=0x7f => 1,
        0xc2..=0xdf => 2,
        0xe0..=0xef => 3,
        0xf0..=0xf4 => 4,
        _ => return None,
    };
    std::str::from_utf8(bytes.get(..size)?).ok()?.chars().next()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn lower(text: &[u8]) -> Vec<u8> {
        let mut text = text.to_vec();
        let length = make_lower(&mut text);
        text.truncate(length);
        text
    }

    fn upper(text: &[u8]) -> Vec<u8> {
        let mut text = text.to_vec();
        let length = make_upper(&mut text);
        text.truncate(length);
        text
    }

    #[test]
    fn tables() {
        assert!(UPPER_OF.windows(2).all(|pair| pair[0].0 < pair[1].0));
        assert!(LOWER_OF.windows(2).all(|pair| pair[0].0 < pair[1].0));
        for (upper, lower) in LOWER_OF {
            assert_eq!(upper_code(u32::from(lower)), u32::from(upper));
        }
    }

    #[test]
    fn words() {
        for (small, big) in [
            ("pokémon 2", "POKÉMON 2"),
            ("ελλάδα", "ΕΛΛΆΔΑ"),
            ("ёлка", "ЁЛКА"),
            ("tiếng việt", "TIẾNG VIỆT"),
            ("日本語 한국어 🎮", "日本語 한국어 🎮"),
        ] {
            assert_eq!(upper(small.as_bytes()), big.as_bytes());
            assert_eq!(lower(big.as_bytes()), small.as_bytes());
        }
        assert_eq!(upper("ılık".as_bytes()), b"ILIK"); // shorter
    }

    #[test]
    fn invalid_utf8_is_kept() {
        assert_eq!(lower(b"CAF\xe9.ZIP"), b"caf\xe9.zip");
        assert_eq!(upper(b"\xff\xc3"), b"\xff\xc3");
        assert_eq!(lower(b"A\xf0\x9f"), b"a\xf0\x9f");
    }
}
