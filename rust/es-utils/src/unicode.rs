//! Reading text one character at a time.

/// The characters of `text`, as numbers. Every sequence gives a number, even an invalid one, so that
/// two different file names can always be put in order. A lone byte that starts nothing gives `?`.
/// What is missing from a character cut by the end of the text counts as zeros.
pub struct Codes<'a> {
    text: &'a [u8],
    position: usize,
}

impl<'a> Codes<'a> {
    pub fn new(text: &'a [u8]) -> Self {
        Codes { text, position: 0 }
    }

    /// The byte that ended the last character.
    pub fn last_byte(&self) -> u8 {
        self.byte(self.position.wrapping_sub(1))
    }

    fn byte(&self, position: usize) -> u8 {
        self.text.get(position).copied().unwrap_or(0)
    }

    /// Reads `size` bytes: `first` of the bits of the first one, then 6 from each of the others.
    fn sequence(&mut self, size: usize, first: u8) -> u32 {
        let mut code = u32::from(self.byte(self.position) & first);
        for i in 1..size {
            code = (code << 6) | u32::from(self.byte(self.position + i) & 0x3f);
        }
        self.position += size;
        code
    }
}

impl Iterator for Codes<'_> {
    type Item = u32;

    #[inline]
    fn next(&mut self) -> Option<u32> {
        let byte = *self.text.get(self.position)?;
        let left = self.text.len() - self.position;
        Some(match byte {
            0..=0x7f => {
                self.position += 1;
                u32::from(byte)
            }
            0xf0.. if left > 2 => self.sequence(4, 0x07),
            0xe0.. if left > 1 => self.sequence(3, 0x0f),
            0xc0.. => self.sequence(2, 0x1f),
            _ => {
                self.position += 1;
                u32::from(b'?')
            }
        })
    }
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
}
