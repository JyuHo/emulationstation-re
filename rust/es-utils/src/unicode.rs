//! Reading and writing text one character at a time.

/// The byte at `position`, or 0 after the end of the text.
fn byte(text: &[u8], position: usize) -> u8 {
    text.get(position).copied().unwrap_or(0)
}

/// Reads `size` bytes: the bits `first` of the first one, then 6 from each of the others.
fn sequence(text: &[u8], start: usize, size: usize, first: u8) -> (u32, usize) {
    let lead = u32::from(byte(text, start) & first);
    let code = (1..size).fold(lead, |code, i| {
        (code << 6) | u32::from(byte(text, start + i) & 0x3f)
    });
    (code, start + size)
}

/// The number of the character at `start`, and where the next one starts. Every sequence gives a
/// number, even an invalid one, so that two different file names can always be put in order. A lone
/// byte that starts nothing gives `?`. What is missing from a character cut by the end of the text
/// counts as zeros, and the next one then starts after the end.
#[inline]
fn decode(text: &[u8], start: usize) -> (u32, usize) {
    let lead = byte(text, start);
    let left = text.len().saturating_sub(start);
    match lead {
        0..=0x7f => (u32::from(lead), start + 1),
        0xf0.. if left > 2 => sequence(text, start, 4, 0x07),
        0xe0.. if left > 1 => sequence(text, start, 3, 0x0f),
        0xc0.. => sequence(text, start, 2, 0x1f),
        _ => (u32::from(b'?'), start + 1),
    }
}

/// The number of the character at `cursor`, and where the next one starts: at most the end of the text.
/// From there on, it is 0 and the cursor still moves by one.
#[inline]
pub fn code_at(text: &[u8], cursor: usize) -> (u32, usize) {
    if cursor >= text.len() {
        return (0, cursor.saturating_add(1));
    }
    let (code, next) = decode(text, cursor);
    (code, next.min(text.len()))
}

/// The characters of a text, as numbers.
pub struct Codes<'a> {
    text: &'a [u8],
    position: usize,
}

impl<'a> Codes<'a> {
    pub fn new(text: &'a [u8]) -> Self {
        Codes { text, position: 0 }
    }

    /// The byte that ended the last character, 0 if the text ended before.
    pub fn last_byte(&self) -> u8 {
        byte(self.text, self.position.wrapping_sub(1))
    }
}

impl Iterator for Codes<'_> {
    type Item = u32;

    #[inline]
    fn next(&mut self) -> Option<u32> {
        if self.position >= self.text.len() {
            return None;
        }
        let (code, next) = decode(self.text, self.position);
        self.position = next;
        Some(code)
    }
}

/// A character as UTF-8. Any number of 21 bits is written, even if it is not a character; a larger one
/// gives `?`.
pub fn write_code(code: u32, mut out: impl FnMut(&[u8])) {
    let part = |shift: u32| ((code >> shift) & 0x3f) as u8 | 0x80;
    let lead = |shift: u32, mark: u8| (code >> shift) as u8 | mark;
    match code {
        0..=0x7f => out(&[code as u8]),
        0x80..=0x7ff => out(&[lead(6, 0xc0), part(0)]),
        0x800..=0xffff => out(&[lead(12, 0xe0), part(6), part(0)]),
        0x1_0000..=0x1f_ffff => out(&[lead(18, 0xf0), part(12), part(6), part(0)]),
        _ => out(b"?"),
    }
}

/// True for the bytes that continue a character.
fn continues(byte: u8) -> bool {
    byte & 0xc0 == 0x80
}

/// The start of the character after `cursor`.
pub fn next_cursor(text: &[u8], cursor: usize) -> usize {
    if cursor >= text.len() {
        return cursor;
    }
    let after = &text[cursor + 1..];
    cursor + 1 + after.iter().take_while(|b| continues(**b)).count()
}

/// The start of the character before `cursor`.
pub fn previous_cursor(text: &[u8], cursor: usize) -> usize {
    (0..cursor)
        .rev()
        .find(|position| !continues(byte(text, *position)))
        .unwrap_or(0)
}

/// Moves by `amount` characters, to the left if it is negative, and stops at the ends of the text.
pub fn move_cursor(text: &[u8], mut cursor: usize, amount: i32) -> usize {
    let step = if amount < 0 {
        previous_cursor
    } else {
        next_cursor
    };
    for _ in 0..amount.unsigned_abs() {
        let moved = step(text, cursor);
        if moved == cursor {
            break;
        }
        cursor = moved;
    }
    cursor
}

#[cfg(test)]
mod tests {
    use super::*;

    fn codes(text: &[u8]) -> Vec<u32> {
        Codes::new(text).collect()
    }

    #[test]
    fn valid_text() {
        let text = "aé日🎮z";
        let expected: Vec<u32> = text.chars().map(u32::from).collect();
        assert_eq!(codes(text.as_bytes()), expected);
        assert!(codes(b"").is_empty());
    }

    #[test]
    fn invalid_text() {
        assert_eq!(codes(b"\x80a"), [0x3f, 0x61]);
        for cut in [
            &b"\xc3"[..],
            b"\xe6",
            b"\xe6\x97",
            b"\xf0",
            b"\xf0\x9f",
            b"\xf0\x9f\x8e",
        ] {
            assert_eq!(codes(cut).len(), 1, "{cut:x?}");
        }
    }

    #[test]
    fn cut_text_ends_at_its_end() {
        assert_eq!(code_at(b"a\xe6\x97", 1).1, 3);
        assert_eq!(code_at(b"a", 1), (0, 2));
        assert_eq!(code_at("é".as_bytes(), 0), (0xe9, 2));
    }

    #[test]
    fn writing() {
        for letter in "aé日🎮\u{ffff}".chars() {
            let mut text = Vec::new();
            write_code(u32::from(letter), |piece| text.extend_from_slice(piece));
            assert_eq!(text, letter.to_string().as_bytes());
        }
        write_code(0x20_0000, |piece| assert_eq!(piece, b"?"));
    }

    #[test]
    fn cursors() {
        let text = "aé日".as_bytes(); // characters at 0, 1 and 3
        assert_eq!(move_cursor(text, 0, 2), 3);
        assert_eq!(move_cursor(text, 0, 9), 6);
        assert_eq!(move_cursor(text, 6, -2), 1);
        assert_eq!(move_cursor(text, 6, i32::MIN), 0);
        assert_eq!(move_cursor(text, 4, 0), 4);
        assert_eq!(next_cursor(b"", 0), 0);
    }
}
