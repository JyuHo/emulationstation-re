//! The keyboard on the screen to type a text: its keys, what they write, and the keys that change the others.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::korean::is_korean;
use crate::widget::{Canvas, Widget};
use std::any::Any;

pub const COLUMNS: usize = 13;
pub const ROWS: usize = 5;

/// The letters of a row: alone, with shift, with alt, with both. A space is a key without a letter.
type Row = [&'static str; 4];
type Layout = [Row; 4];

const US: Layout = [
    [
        "1234567890_+",
        "!@#$%^&*()-=",
        "1234567890_+",
        "!@#$%^&*()-=",
    ],
    [
        "qwertyuiop{}",
        "QWERTYUIOP[]",
        "àäèëìïòöùü¨¿",
        "àäèëìïòöùü¨¿",
    ],
    [
        "asdfghjkl;\"|",
        "ASDFGHJKL:'\\",
        "áâéêíîóôúûñ¡",
        "áâéêíîóôúûñ¡",
    ],
    ["~zxcvbnm,.?", "`ZXCVBNM<>/", "€          ", "€          "],
];

const FRENCH: Layout = [
    [
        "&é\"'(#è!çà)-",
        "1234567890@_",
        "1234567890@_",
        "1234567890@_",
    ],
    [
        "azertyuiop^$",
        "AZERTYUIOP¨*",
        "àäëìïòöü\\|§°",
        "àäëìïòöü\\|§°",
    ],
    [
        "qsdfghjklmù`",
        "QSDFGHJKLM%£",
        "áâêíîóôúûñ¡¿",
        "áâêíîóôúûñ¡¿",
    ],
    ["<wxcvbn,;:=", ">WXCVBN?./+", "€[]{}      ", "€[]{}      "],
];

const KOREAN: Layout = [
    [
        "1234567890-=",
        "!@#$%^&*()_+",
        "1234567890-=",
        "!@#$%^&*()_+",
    ],
    [
        "ㅂㅈㄷㄱㅅㅛㅕㅑㅐㅔ[]",
        "ㅃㅉㄸㄲㅆㅛㅕㅑㅒㅖ{}",
        "qwertyuiop[]",
        "QWERTYUIOP{}",
    ],
    [
        "ㅁㄴㅇㄹㅎㅗㅓㅏㅣ;'\\",
        "ㅁㄴㅇㄹㅎㅗㅓㅏㅣ:\"|",
        "asdfghjkl;'\\",
        "ASDFGHJKL:\"|",
    ],
    [
        "ㅋㅌㅊㅍㅠㅜㅡ,./`",
        "ㅋㅌㅊㅍㅠㅜㅡ<>?~",
        "zxcvbnm,./`",
        "ZXCVBNM<>?~",
    ],
];

/// The one of a language, that can have a country: `fr_CA`.
fn layout(language: &[u8]) -> &'static Layout {
    let name = language.split(|byte| *byte == b'_').next();
    match name.unwrap_or_default().to_ascii_lowercase().as_slice() {
        b"fr" => &FRENCH,
        b"ko" => &KOREAN,
        _ => &US,
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Kind {
    Letter,
    Space,
    Delete,
    Ok,
    Shift,
    Alt,
    /// Empties the text.
    Reset,
    Cancel,
}

/// Its first column and its first row, then how many it takes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Place {
    pub column: i32,
    pub row: i32,
    pub columns: i32,
    pub rows: i32,
}

#[derive(Clone, Copy, Debug)]
pub struct Key {
    pub kind: Kind,
    pub place: Place,
    /// As in a [`Row`]. The icons are letters of the font.
    labels: [&'static str; 4],
}

/// The keys that are not letters: at the end of the rows, then the last row.
const DELETE: Key = special(Kind::Delete, [12, 0, 1, 1], ["\u{f177}"; 4]);
const OK: Key = special(Kind::Ok, [12, 1, 1, 2], ["\u{f058}"; 4]);
const NEW_LINE: &str = "\u{f149}";
const ALT: Key = special(Kind::Alt, [11, 3, 2, 1], ["\u{f141}"; 4]);
const LAST_ROW: [Key; 4] = [
    special(Kind::Shift, [0, 4, 2, 1], ["\u{f176}"; 4]),
    special(Kind::Space, [2, 4, 7, 1], [" ", " ", "SPACE", "SPACE"]),
    special(Kind::Reset, [9, 4, 2, 1], ["RESET"; 4]),
    special(Kind::Cancel, [11, 4, 2, 1], ["CANCEL"; 4]),
];

const fn special(
    kind: Kind,
    [column, row, columns, rows]: [i32; 4],
    labels: [&'static str; 4],
) -> Key {
    let place = Place {
        column,
        row,
        columns,
        rows,
    };
    Key {
        kind,
        place,
        labels,
    }
}

/// The letters of a row, one key after the other.
fn letters(row: Row) -> impl Iterator<Item = [&'static str; 4]> {
    let mut rests = row;
    std::iter::from_fn(move || {
        let mut key = [""; 4];
        for (letter, rest) in key.iter_mut().zip(&mut rests) {
            let end = rest.chars().next()?.len_utf8();
            (*letter, *rest) = rest.split_at(end);
        }
        Some(key.map(|letter| if letter == " " { "" } else { letter }))
    })
}

fn keys(layout: &Layout, is_multi_line: bool) -> Vec<Key> {
    let mut ok = OK;
    if is_multi_line {
        ok.labels[1..].fill(NEW_LINE);
    }
    let ends = [Some(DELETE), Some(ok), None, Some(ALT)];
    let mut keys = Vec::new();
    for ((row, letters_of_row), end) in (0..).zip(layout).zip(ends) {
        let place = |column| [column, row, 1, 1];
        let row = (0..).zip(letters(*letters_of_row));
        keys.extend(row.map(|(column, labels)| special(Kind::Letter, place(column), labels)));
        keys.extend(end);
    }
    keys.extend(LAST_ROW);
    keys
}

/// What a key asks.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Action {
    Nothing,
    Write(&'static str),
    Accept,
    Reset,
    Cancel,
}

pub struct TextKeyboard {
    pub keys: Vec<Key>,
    is_multi_line: bool,
    pub is_shifted: bool,
    pub is_alt: bool,
}

impl TextKeyboard {
    pub fn new(language: &[u8], is_multi_line: bool) -> Self {
        Self {
            keys: keys(layout(language), is_multi_line),
            is_multi_line,
            is_shifted: false,
            is_alt: false,
        }
    }

    /// What is written on a key now.
    pub fn label(&self, key: &Key) -> &'static str {
        key.labels[usize::from(self.is_shifted) + 2 * usize::from(self.is_alt)]
    }

    pub fn shift(&mut self) {
        self.is_shifted = !self.is_shifted;
    }

    pub fn press(&mut self, key: usize) -> Action {
        let Some(key) = self.keys.get(key).copied() else {
            return Action::Nothing;
        };
        match key.kind {
            Kind::Ok if self.is_multi_line && (self.is_shifted || self.is_alt) => {
                Action::Write("\r\n")
            }
            Kind::Ok => Action::Accept,
            Kind::Delete => Action::Write("\u{8}"),
            Kind::Space => Action::Write(" "),
            Kind::Reset => Action::Reset,
            Kind::Cancel => Action::Cancel,
            Kind::Shift => {
                self.shift();
                Action::Nothing
            }
            Kind::Alt => {
                self.is_shifted = false;
                self.is_alt = !self.is_alt;
                Action::Nothing
            }
            Kind::Letter => self.letter(&key),
        }
    }

    fn letter(&mut self, key: &Key) -> Action {
        let letter = self.label(key);
        if letter.is_empty() {
            return Action::Nothing;
        }
        // a double consonant is for a single letter
        if self.is_shifted && is_korean(letter.as_bytes(), true) {
            self.is_shifted = false;
        }
        Action::Write(letter)
    }

    /// The height of the text, for a font whose lines have this height.
    pub fn text(&self, line: f32) -> f32 {
        if self.is_multi_line {
            line * 4.0
        } else {
            line
        }
    }

    /// The size of the window.
    pub fn size(&self, [width, height]: Pair, line: f32, is_full_screen: bool) -> Pair {
        if is_full_screen {
            return [width, height];
        }
        let usual = height * 0.6;
        let height = if self.is_multi_line {
            usual - line + self.text(line)
        } else {
            usual
        };
        [width * 0.78, height]
    }
}

impl Widget for TextKeyboard {
    /// All of it is in its children.
    fn render(&mut self, _state: &State, _place: &mut Transform, _canvas: &mut dyn Canvas) -> bool {
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn find(keyboard: &TextKeyboard, label: &str) -> usize {
        let mut keys = keyboard.keys.iter();
        keys.position(|key| key.labels[0] == label).unwrap()
    }

    #[test]
    fn layouts_are_full() {
        for layout in [&US, &FRENCH, &KOREAN] {
            let counts = layout.map(|row| row.map(|letters| letters.chars().count()));
            assert_eq!(counts, [[12; 4], [12; 4], [12; 4], [11; 4]]);
            let places = keys(layout, false).into_iter().map(|key| key.place);
            let cells: i32 = places.map(|place| place.columns * place.rows).sum();
            assert_eq!(cells as usize, COLUMNS * ROWS);
        }
    }

    #[test]
    fn languages() {
        let first = |language: &str| {
            let keyboard = TextKeyboard::new(language.as_bytes(), false);
            keyboard.keys[13].labels[0]
        };
        assert_eq!(["fr", "fr_CA", "FR_fr"].map(first), ["a"; 3]);
        assert_eq!(["ko_KR", "ko"].map(first), ["ㅂ"; 2]);
        assert_eq!(["", "en_US", "de", "frisian"].map(first), ["q"; 4]);
    }

    #[test]
    fn letters_follow_shift_and_alt() {
        let mut keyboard = TextKeyboard::new(b"fr", false);
        let [e, w, x, shift, alt] =
            ["é", "w", "n", "\u{f176}", "\u{f141}"].map(|l| find(&keyboard, l));
        assert_eq!(keyboard.press(e), Action::Write("é"));
        assert_eq!(keyboard.press(shift), Action::Nothing);
        assert_eq!(keyboard.press(e), Action::Write("2"));
        assert_eq!(keyboard.press(alt), Action::Nothing);
        assert!(keyboard.is_alt && !keyboard.is_shifted);
        assert_eq!(keyboard.press(w), Action::Write("["));
        assert_eq!(keyboard.press(x), Action::Nothing);
        assert_eq!(keyboard.press(1000), Action::Nothing);
    }

    #[test]
    fn a_double_consonant_releases_shift() {
        let mut keyboard = TextKeyboard::new(b"ko", false);
        let [consonant, digit] = ["ㅂ", "1"].map(|label| find(&keyboard, label));
        keyboard.shift();
        assert_eq!(keyboard.press(digit), Action::Write("!"));
        assert!(keyboard.is_shifted);
        assert_eq!(keyboard.press(consonant), Action::Write("ㅃ"));
        assert!(!keyboard.is_shifted);
    }

    #[test]
    fn ok_can_write_a_line() {
        for (is_multi_line, shifted) in [(false, Action::Accept), (true, Action::Write("\r\n"))] {
            let mut keyboard = TextKeyboard::new(b"en", is_multi_line);
            let ok = find(&keyboard, "\u{f058}");
            assert_eq!(keyboard.press(ok), Action::Accept);
            keyboard.shift();
            assert_eq!(keyboard.press(ok), shifted);
        }
    }

    #[test]
    fn sizes() {
        let one = TextKeyboard::new(b"", false);
        let several = TextKeyboard::new(b"", true);
        assert_eq!(one.size([1000.0, 500.0], 20.0, false), [780.0, 300.0]);
        assert_eq!(several.size([1000.0, 500.0], 20.0, false), [780.0, 360.0]);
        assert_eq!(several.size([1000.0, 500.0], 20.0, true), [1000.0, 500.0]);
        assert_eq!((one.text(20.0), several.text(20.0)), (20.0, 80.0));
    }
}
