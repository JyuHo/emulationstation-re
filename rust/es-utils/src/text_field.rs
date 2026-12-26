//! A field where a text is typed: the text, its cursor, the keys that move it, and what is seen of a long text. C++
//! draws the letters and measures them.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::{Rect, Transform};
use crate::korean::type_letter;
use crate::unicode::{move_cursor, previous_cursor};
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// Around the text, both sides together.
const PADDING: Pair = [10.0, 2.0];
/// In milliseconds: before the cursor moves again while a key is held, then between its moves.
const REPEAT_DELAY: i32 = 500;
const REPEAT_TIME: i32 = 28;
/// The cursor is seen for half of this time.
const BLINK: i32 = 1000;

/// Types into a text at its cursor, which is a position in bytes. "\b" erases the character before the cursor, and a
/// Korean letter joins the one before it. Anything else is inserted: an input method sends whole syllables or words.
pub fn type_text(text: &mut Vec<u8>, cursor: &mut usize, typed: &[u8]) {
    let start = previous_cursor(text, *cursor);
    if typed.first() == Some(&b'\x08') {
        text.drain(start..*cursor);
        *cursor = start;
    } else if let Some(joined) = join(&text[start..*cursor], typed) {
        text.splice(start..*cursor, joined.bytes());
        *cursor = start + joined.len();
    } else {
        text.splice(*cursor..*cursor, typed.iter().copied());
        *cursor += typed.len();
    }
}

fn join(before: &[u8], typed: &[u8]) -> Option<String> {
    let only = |text: &[u8]| {
        let mut letters = std::str::from_utf8(text).ok()?.chars();
        letters.next().filter(|_| letters.next().is_none())
    };
    type_letter(u32::from(only(before)?), u32::from(only(typed)?))
}

/// The keys of a keyboard that a field knows.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Key {
    Other,
    Return,
    Escape,
    Home,
    End,
    Delete,
}

#[derive(Clone, Copy, Debug)]
#[repr(C)]
pub struct Press {
    pub is_keyboard: bool,
    pub is_down: bool,
    /// The button that accepts.
    pub is_ok: bool,
    /// Up or down.
    pub is_vertical: bool,
    /// -1 for the left, 1 for the right.
    pub side: i8,
    pub key: Key,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Editing {
    Same,
    Start,
    Stop,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Change {
    Nothing,
    Cursor,
    Text,
    /// The cursor is after the character that Delete erases: it is left to erase once the text has followed.
    Erase,
}

/// What a key does. `editing` is left to C++, that tells the system.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Reply {
    pub is_used: bool,
    pub editing: Editing,
    pub change: Change,
}

impl Reply {
    const fn new(is_used: bool, editing: Editing, change: Change) -> Self {
        Self {
            is_used,
            editing,
            change,
        }
    }
}

pub struct TextField {
    pub text: Vec<u8>,
    /// A position in bytes.
    pub cursor: usize,
    /// The height of a line.
    line: f32,
    color: u32,
    pub is_focused: bool,
    pub is_editing: bool,
    /// The system does not know yet that a text is typed: a key is still held.
    pub is_waiting: bool,
    /// Where the cursor goes while a key is held.
    side: i32,
    held: i32,
    blink: i32,
    /// Where the cursor is in the text, in pixels.
    place: Pair,
    scroll: Pair,
}

impl TextField {
    /// `line`: the height of a line. `color`: the one of the text.
    pub fn new(line: f32, color: u32) -> Self {
        Self {
            text: Vec::new(),
            cursor: 0,
            line,
            color,
            is_focused: false,
            is_editing: false,
            is_waiting: false,
            side: 0,
            held: 0,
            blink: 0,
            place: [0.0; 2],
            scroll: [0.0; 2],
        }
    }

    pub fn set_text(&mut self, text: &[u8]) {
        self.text = text.to_vec();
        self.cursor = self.cursor.min(self.text.len());
    }

    pub fn set_cursor(&mut self, cursor: usize) {
        self.cursor = cursor.min(self.text.len());
    }

    fn go(&mut self, by: i32) {
        self.cursor = move_cursor(&self.text, self.cursor, by);
    }

    pub fn is_multi_line(&self, size: Pair) -> bool {
        size[1] > self.line * 1.25
    }

    /// The room of the text.
    pub fn room(size: Pair) -> Pair {
        [size[0] - PADDING[0], size[1] - PADDING[1]]
    }

    /// The cursor is at this `place` in the text. If it is followed, the text moves to show it.
    pub fn set_place(&mut self, place: Pair, size: Pair, is_followed: bool) {
        self.place = place;
        if !is_followed {
            return;
        }
        let axis = usize::from(self.is_multi_line(size));
        let room = Self::room(size)[axis];
        let end = place[axis] + if axis == 1 { self.line } else { 0.0 };
        let scroll = &mut self.scroll[axis];
        if *scroll + room < end {
            *scroll = if axis == 1 {
                place[1] - room + self.line
            } else {
                place[0] - room
            };
        } else if *scroll > place[axis] {
            *scroll = place[axis];
        }
    }

    /// Moves the cursor once if a key is held for long enough. To call until it does not: the text follows each move.
    pub fn repeat(&mut self) -> bool {
        let moves = self.side != 0 && self.held >= REPEAT_TIME;
        if moves {
            self.held -= REPEAT_TIME;
            self.go(self.side);
        }
        moves
    }

    pub fn write(&mut self, typed: &[u8]) {
        if self.is_editing {
            self.side = 0;
            type_text(&mut self.text, &mut self.cursor, typed);
        }
    }

    pub fn press(&mut self, press: Press, size: Pair) -> Reply {
        if !press.is_down {
            if press.side != 0 {
                self.side = 0;
            }
            return Reply::new(false, Editing::Same, Change::Nothing);
        }
        if press.is_vertical {
            let editing = if self.is_editing {
                Editing::Stop
            } else {
                Editing::Same
            };
            return Reply::new(false, editing, Change::Nothing);
        }
        if self.is_editing {
            return self.edit(press, size);
        }
        let starts = self.is_focused && (press.is_ok || press.key == Key::Return);
        if starts {
            Reply::new(true, Editing::Start, Change::Nothing)
        } else {
            Reply::new(false, Editing::Same, Change::Nothing)
        }
    }

    fn edit(&mut self, press: Press, size: Pair) -> Reply {
        let change = match press.key {
            Key::Return if self.is_multi_line(size) => {
                self.write(b"\n");
                Change::Text
            }
            Key::Return | Key::Escape => {
                return Reply::new(false, Editing::Stop, Change::Nothing);
            }
            _ if press.side != 0 => {
                self.blink = 0;
                self.side = press.side.into();
                self.held = REPEAT_TIME - REPEAT_DELAY;
                self.go(self.side);
                Change::Cursor
            }
            Key::Home => {
                self.cursor = 0;
                Change::Cursor
            }
            Key::End => {
                self.cursor = self.text.len();
                Change::Cursor
            }
            Key::Delete if self.cursor < self.text.len() => {
                self.go(1);
                Change::Erase
            }
            Key::Delete | Key::Other => Change::Nothing,
        };
        let is_used = press.is_keyboard || press.side != 0;
        Reply::new(is_used, Editing::Same, change)
    }

    /// Out of the part where the text is cut.
    fn draw_cursor(&self, opacity: u8, canvas: &mut dyn Canvas) {
        if self.is_editing && self.blink >= BLINK / 2 && self.side == 0 {
            return;
        }
        let opacity = if self.is_editing {
            opacity
        } else {
            (f32::from(opacity) * 0.25) as u8
        };
        let height = self.line * 0.8;
        let [x, y] = self.place;
        let area = [x, y + (self.line - height) / 2.0, 2.0, height];
        canvas.rect(area, (self.color & 0xFFFF_FF00) | u32::from(opacity));
    }
}

impl Widget for TextField {
    fn update(&mut self, _state: &mut State, elapsed: i32) {
        self.blink += elapsed;
        if self.blink >= BLINK {
            self.blink = 0;
        }
        if self.side != 0 {
            self.held += elapsed;
        }
    }

    /// Its frame is its child.
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        canvas.shows(place, state.place.size)
    }

    fn render_over(&mut self, state: &State, place: &Transform, canvas: &mut dyn Canvas) {
        let mut place = *place;
        place.0[12] += PADDING[0] / 2.0;
        place.0[13] += PADDING[1] / 2.0;

        let [left, top] = [place.0[12], place.0[13]];
        let [width, height] = Self::room(state.place.size);
        let end = place.apply([width, height, 0.0]);
        canvas.push_area(Rect::new(
            left as i32,
            top as i32,
            (end[0] - left) as i32,
            (end[1] - top) as i32,
        ));
        place.translate([-self.scroll[0], -self.scroll[1], 0.0]);
        canvas.set_matrix(&place);
        canvas.text(&place, None);
        canvas.pop_area();

        self.draw_cursor(state.place.opacity, canvas);
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Types each text in turn, from a text whose cursor is where | is.
    fn typed(start: &str, parts: &[&str]) -> String {
        let mut cursor = start.find('|').unwrap();
        let mut text = start.replace('|', "").into_bytes();
        for part in parts {
            type_text(&mut text, &mut cursor, part.as_bytes());
        }
        text.insert(cursor, b'|');
        String::from_utf8(text).unwrap()
    }

    #[test]
    fn typing() {
        assert_eq!(typed("|", &["a", "é", "b"]), "aéb|");
        assert_eq!(typed("a|c", &["b"]), "ab|c");
        assert_eq!(typed("|", &["Zelda"]), "Zelda|");
        assert_eq!(typed("a|", &["\r\n", "b"]), "a\r\nb|");
        assert_eq!(typed("é|a", &["\x08"]), "|a");
        assert_eq!(typed("|a", &["\x08"]), "|a");
        assert_eq!(typed("|a", &[""]), "|a");
    }

    /// From the keyboard on the screen.
    #[test]
    fn typing_korean_letters() {
        assert_eq!(typed("|", &["ㅎ", "ㅏ", "ㄴ", "ㄱ", "ㅡ", "ㄹ"]), "한글|");
        assert_eq!(typed("|", &["ㅎ", "ㅏ", "ㄴ", "ㅏ"]), "하나|");
        assert_eq!(typed("a|b", &["ㄱ", "ㅏ"]), "a가|b");
        assert_eq!(typed("한|", &["\x08"]), "|");
        assert_eq!(typed("é|", &["ㄱ"]), "éㄱ|");
    }

    /// From the input method of the system.
    #[test]
    fn typing_korean_syllables() {
        assert_eq!(typed("|", &["한", "글"]), "한글|");
        assert_eq!(typed("|", &["한글", "게임"]), "한글게임|");
        assert_eq!(typed("한|임", &["글", "게"]), "한글게|임");
        assert_eq!(typed("ㅎ|", &["한"]), "ㅎ한|");
        assert_eq!(typed("한글|", &[" ", "2"]), "한글 2|");
        assert_eq!(typed("|", &["하", "ㄴ"]), "한|");
    }

    const LINE: Pair = [110.0, 22.0];

    fn field(text: &str) -> TextField {
        let mut field = TextField::new(20.0, 0x1122_33FF);
        field.set_text(text.as_bytes());
        field.is_editing = true;
        field
    }

    fn key(key: Key) -> Press {
        Press {
            is_keyboard: true,
            is_down: true,
            is_ok: false,
            is_vertical: false,
            side: 0,
            key,
        }
    }

    #[test]
    fn keys_of_a_field() {
        let mut field = field("été");
        assert_eq!(field.press(key(Key::End), LINE).change, Change::Cursor);
        assert_eq!(field.cursor, 5);
        assert_eq!(field.press(key(Key::Delete), LINE).change, Change::Nothing);
        field.press(key(Key::Home), LINE);
        assert_eq!(field.press(key(Key::Delete), LINE).change, Change::Erase);
        field.write(b"\x08");
        assert_eq!(field.text, "té".as_bytes());
        let end = Reply::new(false, Editing::Stop, Change::Nothing);
        assert_eq!(field.press(key(Key::Return), LINE), end);
        assert!(field.press(key(Key::Return), [110.0, 80.0]).is_used);
        assert_eq!(field.text, "\nté".as_bytes());

        field.is_editing = false;
        assert!(!field.press(key(Key::Return), LINE).is_used);
        field.is_focused = true;
        assert_eq!(field.press(key(Key::Return), LINE).editing, Editing::Start);
    }

    #[test]
    fn a_held_key_moves_the_cursor() {
        let mut field = field("abcdef");
        let mut state = State::default();
        let right = Press {
            side: 1,
            ..key(Key::Other)
        };
        field.press(right, LINE);
        field.update(&mut state, 499);
        assert!(!field.repeat() && field.cursor == 1);
        field.update(&mut state, 29);
        assert!(field.repeat() && field.repeat() && !field.repeat());
        assert_eq!(field.cursor, 3);
        let released = Press {
            is_down: false,
            ..right
        };
        field.press(released, LINE);
        field.update(&mut state, 1000);
        assert!(!field.repeat() && field.cursor == 3);
    }

    #[test]
    fn the_text_follows_the_cursor() {
        let mut field = field("");
        field.set_place([150.0, 0.0], LINE, false);
        assert_eq!(field.scroll, [0.0, 0.0]);
        field.set_place([150.0, 0.0], LINE, true);
        assert_eq!(field.scroll, [50.0, 0.0]);
        field.set_place([30.0, 0.0], LINE, true);
        assert_eq!(field.scroll, [30.0, 0.0]);
        field.set_place([0.0, 80.0], [110.0, 82.0], true);
        assert_eq!(field.scroll, [30.0, 20.0]);
    }
}
