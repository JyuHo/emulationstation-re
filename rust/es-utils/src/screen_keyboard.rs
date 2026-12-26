//! The keyboard on the screen, where the user chooses the keys of a button.

use crate::text::{extract, find, replace};

/// The names of the keys, as in `kblayout.svg`. A wide key has several places, an empty one is a hole. The rows do not
/// have the same length.
const ROWS: [&[&str]; 6] = [
    &[
        "KEY_ESC",
        "",
        "KEY_F1",
        "KEY_F2",
        "KEY_F3",
        "KEY_F4",
        "KEY_F5",
        "KEY_F6",
        "KEY_F7",
        "KEY_F8",
        "KEY_F9",
        "KEY_F10",
        "KEY_F11",
        "KEY_F12",
        "KEY_PRINT",
        "KEY_SCROLLLOCK",
        "KEY_PAUSE",
        "KEY_NONE",
    ],
    &[
        "KEY_GRAVE",
        "KEY_1",
        "KEY_2",
        "KEY_3",
        "KEY_4",
        "KEY_5",
        "KEY_6",
        "KEY_7",
        "KEY_8",
        "KEY_9",
        "KEY_0",
        "KEY_MINUS",
        "KEY_EQUAL",
        "KEY_BACKSPACE",
        "KEY_INSERT",
        "KEY_HOME",
        "KEY_PAGEUP",
        "KEY_NUMLOCK",
        "KEY_KPSLASH",
        "KEY_KPASTERISK",
        "KEY_KPMINUS",
    ],
    &[
        "KEY_TAB",
        "KEY_Q",
        "KEY_W",
        "KEY_E",
        "KEY_R",
        "KEY_T",
        "KEY_Y",
        "KEY_U",
        "KEY_I",
        "KEY_O",
        "KEY_P",
        "KEY_LEFTBRACE",
        "KEY_RIGHTBRACE",
        "KEY_BACKSLASH",
        "KEY_DELETE",
        "KEY_END",
        "KEY_PAGEDOWN",
        "KEY_KP7",
        "KEY_KP8",
        "KEY_KP9",
        "KEY_KPPLUS",
    ],
    &[
        "KEY_CAPSLOCK",
        "KEY_A",
        "KEY_S",
        "KEY_D",
        "KEY_F",
        "KEY_G",
        "KEY_H",
        "KEY_J",
        "KEY_K",
        "KEY_L",
        "KEY_SEMICOLON",
        "KEY_APOSTROPHE",
        "KEY_ENTER",
        "KEY_ENTER",
        "",
        "",
        "",
        "KEY_KP4",
        "KEY_KP5",
        "KEY_KP6",
        "KEY_KPPLUS",
        "BTN_LEFT",
        "BTN_MIDDLE",
        "BTN_RIGHT",
    ],
    &[
        "KEY_LEFTSHIFT",
        "KEY_Z",
        "KEY_X",
        "KEY_C",
        "KEY_V",
        "KEY_B",
        "KEY_N",
        "KEY_M",
        "KEY_COMMA",
        "KEY_DOT",
        "KEY_SLASH",
        "KEY_RIGHTSHIFT",
        "KEY_RIGHTSHIFT",
        "KEY_RIGHTSHIFT",
        "",
        "KEY_UP",
        "",
        "KEY_KP1",
        "KEY_KP2",
        "KEY_KP3",
        "KEY_KPENTER",
        "BTN_LEFT",
        "BTN_MIDDLE",
        "BTN_RIGHT",
    ],
    &[
        "KEY_LEFTCTRL",
        "KEY_LEFTMETA",
        "KEY_LEFTALT",
        "KEY_SPACE",
        "KEY_SPACE",
        "KEY_SPACE",
        "KEY_SPACE",
        "KEY_SPACE",
        "KEY_SPACE",
        "KEY_RIGHTALT",
        "KEY_RIGHTMETA",
        "KEY_MENU",
        "KEY_RIGHTCTRL",
        "KEY_RIGHTCTRL",
        "KEY_LEFT",
        "KEY_DOWN",
        "KEY_RIGHT",
        "KEY_KP0",
        "KEY_KP0",
        "KEY_KPDOT",
        "KEY_KPENTER",
        "BTN_LEFT",
        "BTN_MIDDLE",
        "BTN_RIGHT",
    ],
];

/// Column, then row.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Place {
    pub x: usize,
    pub y: usize,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Direction {
    Left,
    Right,
    Up,
    Down,
}

/// The place of a key, the last row first. None if it is not on the keyboard.
pub fn find_key(name: &[u8]) -> Option<Place> {
    let rows = ROWS.iter().enumerate().rev();
    rows.flat_map(|(y, row)| (0..row.len()).map(move |x| Place { x, y }))
        .find(|place| place.key().as_bytes() == name)
}

impl Place {
    /// Empty out of the keyboard.
    pub fn key(self) -> &'static str {
        let row = ROWS.get(self.y);
        row.and_then(|row| row.get(self.x)).copied().unwrap_or("")
    }

    pub fn moved(self, direction: Direction) -> Self {
        // Out of the keyboard there is nowhere to go
        if self.key().is_empty() {
            return self;
        }
        match direction {
            Direction::Left => self.left(),
            Direction::Right => self.right(),
            Direction::Up => self.up(),
            Direction::Down => self.down(),
        }
    }

    /// Another key is there, not a hole nor another place of the key that is left.
    fn is_other_key(self, left: &str) -> bool {
        !self.key().is_empty() && self.key() != left
    }

    /// From the first key to the end of the row.
    fn left(self) -> Self {
        let before = if self.x == 0 {
            ROWS[self.y].len()
        } else {
            self.x
        };
        let places = (0..before).rev().map(|x| Self { x, ..self });
        let mut others = places.filter(|place| place.is_other_key(self.key()));
        others.next().unwrap_or(Self { x: 0, ..self })
    }

    /// From the last key to the start of the row.
    fn right(self) -> Self {
        let places = (self.x + 1..ROWS[self.y].len()).map(|x| Self { x, ..self });
        let mut others = places.filter(|place| place.is_other_key(self.key()));
        others.next().unwrap_or(Self { x: 0, ..self })
    }

    fn up(self) -> Self {
        if self.y == 0 {
            return self.enter(ROWS.len() - 1).before_hole();
        }
        let mut place = self.enter(self.y - 1);
        while place.y > 0 && !place.is_other_key(self.key()) {
            place = place.enter(place.y - 1);
        }
        place.before_hole()
    }

    fn down(self) -> Self {
        let places = (self.y + 1..ROWS.len()).map(|y| Self { y, ..self });
        let mut others = places.filter(|place| place.is_other_key(self.key()));
        others.next().unwrap_or_else(|| self.enter(0)).before_hole()
    }

    /// The same column of another row, or its last key if it is shorter.
    fn enter(self, y: usize) -> Self {
        Self {
            x: self.x.min(ROWS[y].len() - 1),
            y,
        }
    }

    /// The key at the left of a hole.
    fn before_hole(mut self) -> Self {
        while self.x > 0 && self.key().is_empty() {
            self.x -= 1;
        }
        self
    }
}

const KEY: &[u8] = b"fill:#808080";

/// The picture of the keyboard with the colors of its keys: `active` are those the button had, that are seen until the
/// user takes some (`taken`).
pub fn paint(svg: &[u8], active: &[&[u8]], taken: &[&[u8]], current: &[u8]) -> Vec<u8> {
    let (lit, color): (_, &[u8]) = if taken.is_empty() {
        (active, b"fill:#AB4F6F")
    } else {
        (taken, b"fill:#395DAE")
    };

    let mut painted = Vec::with_capacity(svg.len());
    let mut position = 0;
    extract(svg, b"<rect", b"/>", true, |key| {
        let start = find(svg, key, position).unwrap_or(position);
        painted.extend_from_slice(&svg[position..start]);
        position = start + key.len();

        let is_lit = lit.iter().any(|name| is_named(key, name));
        let color = match (is_named(key, current), is_lit) {
            (true, true) => b"fill:#698DDE",
            (true, false) => b"fill:#597DCE",
            (false, true) => color,
            (false, false) => KEY,
        };
        replace(key, KEY, color, |part| painted.extend_from_slice(part));
    });
    painted.extend_from_slice(&svg[position..]);
    lighten(painted)
}

fn is_named(key: &[u8], name: &[u8]) -> bool {
    let quoted = [b"\"", name, b"\""].concat();
    find(key, &quoted, 0).is_some()
}

/// The colors of the menu, without the styles that change nothing: the picture is read again at each move.
fn lighten(svg: Vec<u8>) -> Vec<u8> {
    const CHANGES: [(&str, &str); 10] = [
        ("fill:#333333", "fill:#242424"),
        ("fill:#808080", "fill:#404040"),
        (";fill-opacity:1;fill-rule:nonzero;stroke:none", ""),
        (";stroke-linejoin:round;stroke-miterlimit:4;stroke-dasharray:none;stroke-dashoffset:0;stroke-opacity:1;paint-order:stroke markers fill", ""),
        (";stroke-width:3.6312573", ""),
        (";stroke-width:4.4454608", ""),
        (";stroke-width:5.34725142", ""),
        (";stroke-width:5.31482887", ""),
        (";stroke-width:5.14240026", ""),
        ("inkscape:connector-curvature=\"0\"", ""),
    ];
    CHANGES.iter().fold(svg, |svg, (what, with)| {
        let mut out = Vec::with_capacity(svg.len());
        replace(&svg, what.as_bytes(), with.as_bytes(), |part| {
            out.extend_from_slice(part)
        });
        out
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn from(name: &str, direction: Direction) -> &'static str {
        find_key(name.as_bytes())
            .expect("a key")
            .moved(direction)
            .key()
    }

    #[test]
    fn moves() {
        assert_eq!(find_key(b"KEY_ESC"), Some(Place { x: 0, y: 0 }));
        assert_eq!(find_key(b"KEY_SPACE"), Some(Place { x: 3, y: 5 }));
        assert_eq!(find_key(b"nothing"), None);

        assert_eq!(from("KEY_ESC", Direction::Right), "KEY_F1");
        assert_eq!(from("KEY_ESC", Direction::Left), "KEY_NONE");
        assert_eq!(from("KEY_NONE", Direction::Right), "KEY_ESC");
        assert_eq!(from("KEY_SPACE", Direction::Right), "KEY_RIGHTALT");
        assert_eq!(from("KEY_SPACE", Direction::Down), "KEY_F2");
        assert_eq!(from("KEY_ESC", Direction::Up), "KEY_LEFTCTRL");
        // The rows above the buttons of the mouse are shorter
        assert_eq!(from("BTN_RIGHT", Direction::Up), "KEY_KPPLUS");
        assert_eq!(from("BTN_RIGHT", Direction::Down), "KEY_NONE");
        let out = Place { x: 21, y: 2 };
        assert_eq!((out.key(), out.moved(Direction::Up)), ("", out));
    }

    #[test]
    fn colors() {
        const SVG: &[u8] =
            b"a<rect id=\"A\" fill:#808080/>b<rect id=\"B\" fill:#808080/>fill:#808080";
        let paint = |active: &[&[u8]], taken: &[&[u8]], current: &str| {
            let painted = paint(SVG, active, taken, current.as_bytes());
            let mut colors = Vec::new();
            for color in String::from_utf8(painted)
                .expect("a text")
                .split('#')
                .skip(1)
            {
                colors.push(color[..6].to_string());
            }
            colors.join(" ")
        };
        assert_eq!(paint(&[], &[], ""), "404040 404040 404040");
        assert_eq!(paint(&[b"A"], &[], "B"), "AB4F6F 597DCE 404040");
        assert_eq!(paint(&[b"A"], &[b"B"], "B"), "404040 698DDE 404040");
        assert_eq!(paint(&[b"A"], &[b"B"], "A"), "597DCE 395DAE 404040");
    }
}
