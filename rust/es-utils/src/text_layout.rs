//! The place that a text takes on the screen: its size, where its lines are cut, and where a cursor is.

use crate::unicode::{code_at, Codes};

/// What the layout asks to a font.
pub trait Font {
    /// How far the letter moves the next one. None if no font has it.
    fn advance(&mut self, letter: u32) -> Option<f32>;

    /// Whether the theme draws a picture for this letter, as for the buttons of a pad.
    fn is_picture(&mut self, letter: u32) -> bool;
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Size {
    pub width: f32,
    pub height: f32,
}

/// The space between the letters and the height of a line, in pixels.
#[derive(Clone, Copy)]
pub struct Spacing {
    pub letters: f32,
    pub line: f32,
}

const NEW_LINE: u32 = '\n' as u32;
const RETURN: u32 = '\r' as u32;
const TAB: u32 = '\t' as u32;

fn is_space(letter: u32) -> bool {
    matches!(letter, 0x20 | 0x09..=0x0d)
}

/// The width of the longest line, and the height of all of them.
pub fn size(text: &[u8], spacing: Spacing, font: &mut impl Font) -> Size {
    let mut longest = 0.0_f32;
    let mut width = 0.0;
    let mut height = spacing.line;
    for letter in Codes::new(text) {
        if font.is_picture(letter) {
            width += spacing.line + spacing.letters;
            continue;
        }
        if letter == NEW_LINE {
            longest = longest.max(width);
            width = 0.0;
            height += spacing.line;
        }
        // Some fonts give a width to the end of a line: it is kept, as what is drawn starts after it
        if let Some(advance) = font.advance(letter) {
            width += advance;
            if letter != NEW_LINE {
                width += spacing.letters;
            }
        }
    }
    Size {
        width: longest.max(width),
        height,
    }
}

/// Where the text goes on after each tab, so that the columns of all the lines are aligned. `start` is the place of the
/// first column, and `gap` the space between two of them.
pub fn tab_stops(
    text: &[u8],
    start: f32,
    gap: f32,
    spacing: Spacing,
    font: &mut impl Font,
) -> Vec<f32> {
    let mut widths: Vec<f32> = Vec::new();
    let mut column = 0;
    let mut width = 0.0;
    for letter in Codes::new(text) {
        if letter == NEW_LINE {
            column = 0;
            width = 0.0;
        } else if letter == TAB {
            match widths.get_mut(column) {
                Some(widest) => *widest = widest.max(width),
                None => widths.push(width),
            }
            column += 1;
            width = 0.0;
        } else if matches!(letter, 0 | RETURN) {
            // They are not drawn
        } else if font.is_picture(letter) {
            width += spacing.line;
        } else if let Some(advance) = font.advance(letter) {
            width += advance + spacing.letters;
        }
    }
    let mut stop = start;
    for width in &mut widths {
        stop += *width + gap;
        *width = stop;
    }
    widths
}

/// Where the first line of the text ends, if it has to be cut to fit: after its last space, or else before
/// the letter that goes over. None if all the text fits, or all but its last letter: a text of the same size as
/// its lines is not cut. 0 if not even a letter fits.
fn cut(text: &[u8], max_width: f32, letters: f32, font: &mut impl Font) -> Option<usize> {
    let mut cursor = 0;
    let mut before = 0;
    let mut after_space = 0;
    let mut width = 0.0;
    while width < max_width && cursor < text.len() {
        before = cursor;
        let (letter, next) = code_at(text, cursor);
        cursor = next;
        if letter == NEW_LINE || letter == '\r' as u32 {
            width = 0.0;
        } else if let Some(advance) = font.advance(letter) {
            width += advance + letters;
        }
        if letter == NEW_LINE {
            after_space = 0; // the line is already cut there
        } else if is_space(letter) {
            after_space = cursor;
        }
    }
    let cut = if after_space > 0 { after_space } else { before };
    (cursor < text.len()).then_some(cut)
}

/// The text with a new line wherever it has to be cut to fit. What comes after a letter that is larger than
/// the lines is left out.
pub fn wrap(mut text: &[u8], max_width: f32, letters: f32, font: &mut impl Font) -> Vec<u8> {
    let mut out = Vec::with_capacity(text.len() + text.len() / 16);
    while let Some(end) = cut(text, max_width, letters, font) {
        if end == 0 {
            return out;
        }
        out.extend(&text[..end]);
        out.push(b'\n');
        text = &text[end..];
    }
    out.extend(text);
    out
}

/// Where the cursor `stop` of the text is, once its lines are cut.
pub fn cursor_place(
    text: &[u8],
    stop: usize,
    max_width: f32,
    spacing: Spacing,
    font: &mut impl Font,
) -> Size {
    let wrapped = wrap(text, max_width, spacing.letters, font);
    let mut place = Size {
        width: 0.0,
        height: 0.0,
    };
    let (mut cursor, mut wrapped_cursor) = (0, 0);
    while cursor < stop {
        let (letter, next) = code_at(text, cursor);
        let (wrapped_letter, wrapped_next) = code_at(&wrapped, wrapped_cursor);
        wrapped_cursor = wrapped_next;
        let is_added = wrapped_letter == NEW_LINE && letter != NEW_LINE;
        if !is_added {
            cursor = next;
        }
        if is_added || letter == NEW_LINE {
            place.width = 0.0;
            place.height += spacing.line;
        } else if let Some(advance) = font.advance(letter) {
            place.width += advance + spacing.letters;
        }
    }
    place
}

pub fn is_arabic(letter: u32) -> bool {
    matches!(
        letter,
        0x0600..=0x06ff | 0x0750..=0x077f | 0x08a0..=0x08ff | 0xfb50..=0xfdff | 0xfe70..=0xfeff
    )
}

/// Whether the letters of the text are to be joined: it is in Arabic, without Latin letters, digits or
/// pictures, that go in the other direction.
pub fn is_joined(text: &[u8], mut is_picture: impl FnMut(u32) -> bool) -> bool {
    let mut has_arabic = false;
    for letter in Codes::new(text) {
        if is_arabic(letter) {
            has_arabic = true;
        } else if char::from_u32(letter).is_some_and(|c| c.is_ascii_alphanumeric())
            || is_picture(letter)
        {
            return false;
        }
    }
    has_arabic
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Letters of 10 pixels. The button is a picture, and the last letter is in no font.
    struct Tens;

    impl Font for Tens {
        fn advance(&mut self, letter: u32) -> Option<f32> {
            match char::from_u32(letter) {
                Some('\n') => Some(0.0),
                Some('W') => Some(100.0),
                Some('\u{ffff}') => None,
                _ => Some(10.0),
            }
        }

        fn is_picture(&mut self, letter: u32) -> bool {
            letter == 0xf000
        }
    }

    const SPACING: Spacing = Spacing {
        letters: 1.0,
        line: 20.0,
    };

    fn sized(text: &str) -> (f32, f32) {
        let size = size(text.as_bytes(), SPACING, &mut Tens);
        (size.width, size.height)
    }

    fn wrapped(text: &str, width: f32) -> String {
        String::from_utf8(wrap(text.as_bytes(), width, 0.0, &mut Tens)).unwrap()
    }

    fn placed(text: &str, stop: usize) -> (f32, f32) {
        let place = cursor_place(text.as_bytes(), stop, 45.0, SPACING, &mut Tens);
        (place.width, place.height)
    }

    #[test]
    fn sizes() {
        assert_eq!(sized(""), (0.0, 20.0));
        assert_eq!(sized("abc"), (33.0, 20.0));
        assert_eq!(sized("a\nbcd\né"), (33.0, 60.0));
        assert_eq!(sized("a\u{f000}\u{ffff}"), (32.0, 20.0));
    }

    #[test]
    fn lines() {
        assert_eq!(wrapped("", 45.0), "");
        assert_eq!(wrapped("abcd", 45.0), "abcd");
        assert_eq!(wrapped("one two three", 45.0), "one \ntwo \nthree");
        assert_eq!(wrapped("a\nb\nc d", 45.0), "a\nb\nc d");
        assert_eq!(wrapped("éééééé", 45.0), "éééé\néé");
        assert_eq!(wrapped("ab Wc", 45.0), "ab \n");
        assert_eq!(wrapped("a b\nééééééé", 45.0), "a b\néééé\nééé");
        assert_eq!(wrapped("abc", 0.0), "");
    }

    #[test]
    fn cursors() {
        assert_eq!(placed("ab cd", 0), (0.0, 0.0));
        assert_eq!(placed("ab cd", 2), (22.0, 0.0));
        assert_eq!(placed("ab cdef", 5), (22.0, 20.0));
        assert_eq!(placed("a\nb", 3), (11.0, 20.0));
        assert_eq!(placed("ab", 9), (99.0, 0.0));
    }

    #[test]
    fn joined_letters() {
        let joined = |text: &str| is_joined(text.as_bytes(), |letter| letter == 0xf000);
        assert!(joined("مرحبا !"));
        assert!(!joined("مرحبا 2"));
        assert!(!joined("مرحبا \u{f000}"));
        assert!(!joined("!"));
    }

    fn stops(text: &str) -> Vec<f32> {
        tab_stops(text.as_bytes(), 100.0, 5.0, SPACING, &mut Tens)
    }

    #[test]
    fn columns() {
        assert_eq!(stops("abc"), []);
        assert_eq!(stops("ab\tc"), [127.0]);
        // The widest first column can be in any line
        assert_eq!(stops("ab\t1\r\nabcd\t2\nno tab, but long\na\t3"), [149.0]);
        // Each column starts after the widest one before it
        assert_eq!(stops("abcd\ta\tb\na\tabc\tb"), [149.0, 187.0]);
        assert_eq!(stops("\u{f000}\u{ffff}\t"), [125.0]);
        assert_eq!(stops("ab\0\tc"), [127.0]);
    }
}
