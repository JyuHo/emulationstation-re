//! First letters of the pinyin of Chinese characters, to search a Chinese title with a Latin keyboard.

use std::sync::OnceLock;

const FIRST: u32 = 0x4e00;
const COUNT: usize = 0x51a6;

/// The initials of each character from U+4E00 to U+9FA5, `-` when there are none. A character that is
/// read in several ways has several.
const TABLE: &str = include_str!("pinyin.txt");

/// The initials of a character: empty if it has none in the table, `None` if it is not in the table.
pub fn initials(code: u32) -> Option<&'static [u8]> {
    static WORDS: OnceLock<Vec<&str>> = OnceLock::new();

    if code == 0x3007 {
        return Some(b"l"); // the character zero, apart from the others
    }
    let index = usize::try_from(code.checked_sub(FIRST)?).ok()?;
    if index >= COUNT {
        return None;
    }
    let word = *WORDS
        .get_or_init(|| TABLE.split_ascii_whitespace().collect())
        .get(index)?;
    Some(if word == "-" { b"" } else { word.as_bytes() })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn table() {
        assert_eq!(TABLE.split_ascii_whitespace().count(), COUNT);
        assert_eq!(initials(u32::from('一')), Some(&b"y"[..]));
        assert_eq!(initials(u32::from('〇')), Some(&b"l"[..]));
        assert_eq!(initials(0x4e06), Some(&b""[..]));
        assert_eq!(initials(0x9fa5), Some(&b"y"[..]));
        assert_eq!(initials(0x9fa6), None);
        assert_eq!(initials(u32::from('a')), None);
    }
}
