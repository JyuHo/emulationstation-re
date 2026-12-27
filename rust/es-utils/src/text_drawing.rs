//! Puts the letters and the pictures of a text on the screen, line after line.

use crate::frame_probe::Vertex;
use crate::geometry::Rect;
use crate::glyphs::{corners, Glyph};
use crate::pictures::fit_pixels;
use crate::text_layout::{tab_stops, Font, Spacing};
use crate::unicode::code_at;

/// Where the text is drawn. It asks its font for the letters, and receives them once they have their place.
pub trait Canvas {
    /// A letter, and the space to add before it. `follows`: the last letter is just before it, and can come closer.
    fn glyph(&mut self, letter: u32, follows: bool) -> Option<(Glyph, f32)>;

    /// The size of the picture that the theme has for a letter, if it can be read.
    fn picture(&mut self, letter: u32) -> Option<(f32, f32)>;

    fn line_width(&mut self, line: &[u8]) -> f32;

    /// The last letter that was asked for.
    fn add_letter(&mut self, corners: &[Vertex; 6]);

    /// The last picture that was asked for.
    fn add_picture(&mut self, area: Rect);
}

/// `Alignment` of `Font.h`.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Alignment {
    Left,
    Center,
    Right,
    Top,
    Bottom,
}

/// How the text is drawn.
#[derive(Clone, Copy)]
pub struct Style {
    pub place: [f32; 2],
    /// The width of the lines, or 0 if they are not aligned
    pub width: f32,
    pub alignment: Alignment,
    /// The height of the letters above the line
    pub top: f32,
    /// The space between two columns
    pub column_gap: f32,
    pub color: u32,
    pub spacing: Spacing,
}

impl Style {
    /// Where the line that starts at `start` starts on the screen.
    fn line_start(&self, text: &[u8], start: usize, canvas: &mut impl Canvas) -> f32 {
        let part = match self.alignment {
            _ if self.width == 0.0 => 0.0,
            Alignment::Center => 2.0,
            Alignment::Right => 1.0,
            _ => 0.0,
        };
        if part == 0.0 {
            return self.place[0];
        }
        let line = text[start..]
            .split(|byte| *byte == b'\n')
            .next()
            .unwrap_or_default();
        self.place[0] + (self.width - canvas.line_width(line)) / part
    }

    /// The place of a picture, as high as the line that is at `y`.
    fn picture_area(&self, (width, height): (f32, f32), x: f32, y: f32) -> Rect {
        let line = self.spacing.line;
        let padding = self.top / 4.0;
        let area = Rect::new(
            x as i32,
            (y - (line + self.top) / 2.0 + padding) as i32,
            (line - 2.0 * padding) as i32,
            (line - padding) as i32,
        );
        let size = fit_pixels(
            (width as i32, height as i32),
            (area.width, area.height),
            false,
        );
        let middle = |start: i32, length: i32, size: i32| {
            (start as f32 + length as f32 / 2.0 - size as f32 / 2.0) as i32
        };
        Rect::new(
            middle(area.x, area.width, size.0),
            middle(area.y, area.height, size.1),
            size.0,
            size.1,
        )
    }
}

/// Follows the parts of the text that have another color: those between brackets.
#[derive(Default)]
struct Brackets {
    round: bool,
    square: bool,
}

impl Brackets {
    /// Whether the letter is in brackets, or is one.
    fn has(&mut self, letter: char) -> bool {
        match letter {
            '(' => self.round = true,
            ')' => self.round = false,
            '[' => self.square = true,
            ']' => self.square = false,
            _ => {}
        }
        self.round || self.square || matches!(letter, ')' | ']')
    }
}

pub fn draw(text: &[u8], style: &Style, font: &mut impl Font, canvas: &mut impl Canvas) {
    let letters = style.spacing.letters;
    let mut x = style.line_start(text, 0, canvas);
    let mut y = style.place[1] + (style.spacing.line + style.top) / 2.0;

    let stops = if style.alignment == Alignment::Left && text.contains(&b'\t') {
        tab_stops(text, x, style.column_gap, style.spacing, font)
    } else {
        Vec::new()
    };
    let mut column = stops.iter();

    let mut brackets = Brackets::default();
    let mut follows = false;
    let mut cursor = 0;
    while cursor < text.len() {
        let (mut letter, next) = code_at(text, cursor);
        cursor = next;
        if let Some(size) = canvas.picture(letter) {
            canvas.add_picture(style.picture_area(size, x, y));
            x += style.spacing.line - 2.0 * (style.top / 4.0);
            continue;
        }
        match char::from_u32(letter) {
            Some('\0' | '\r') => continue,
            Some('\n') => {
                column = stops.iter();
                follows = false;
                y += style.spacing.line;
                x = style.line_start(text, cursor, canvas);
                continue;
            }
            Some('\t') => {
                if let Some(stop) = column.next() {
                    x = *stop;
                    follows = false;
                    continue;
                }
                letter = ' ' as u32;
            }
            _ => {}
        }
        let in_brackets = brackets.has(char::from_u32(letter).unwrap_or_default());
        let Some((glyph, kerning)) = canvas.glyph(letter, follows) else {
            continue;
        };
        let left = x + kerning + glyph.bearing[0];
        let mut corners = corners(&glyph, left, y - glyph.bearing[1], style.color, true);
        if in_brackets {
            // What tells it to `TextCache::setColors`
            corners
                .iter_mut()
                .for_each(|corner| corner.saturation = 0.0);
        }
        canvas.add_letter(&corners);
        x += kerning + glyph.advance + letters;
        follows = true;
    }
}

/// Puts the letters that are read from the right, such as those of Hebrew, in the order in which they are drawn. It is
/// for the systems without the library that knows all the rules.
pub fn from_right(text: &[u8]) -> Vec<u8> {
    let is_from_right = |byte: Option<&u8>| byte.is_some_and(|byte| matches!(byte, 0xd0..=0xdf));
    let mut out = Vec::with_capacity(text.len());
    // Where the part that is read from the right starts
    let mut start = 0;
    let mut place = 0;
    while place < text.len() {
        let length = match text[place] {
            0xc0..=0xdf => 2,
            0xe0..=0xef => 3,
            0xf0..=0xf7 => 4,
            _ => 1,
        };
        let letter = &text[place..text.len().min(place + length)];
        let is_space_between = text[place] == b' '
            && place > 1
            && is_from_right(text.get(place + 1))
            && is_from_right(text.get(place - 2));
        place += letter.len();
        if is_from_right(letter.first()) || is_space_between {
            out.splice(start..start, letter.iter().copied());
        } else {
            out.extend_from_slice(letter);
            start = place;
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Letters of 10 pixels, that are drawn in a list.
    #[derive(Default)]
    struct Page {
        letters: Vec<(f32, f32, bool)>,
        pictures: Vec<Rect>,
    }

    struct TenPixels;

    impl Font for TenPixels {
        fn advance(&mut self, _: u32) -> Option<f32> {
            Some(10.0)
        }

        fn is_picture(&mut self, _: u32) -> bool {
            false
        }
    }

    impl Canvas for Page {
        fn glyph(&mut self, _: u32, follows: bool) -> Option<(Glyph, f32)> {
            let glyph = Glyph {
                size: [8.0, 8.0],
                advance: 10.0,
                ..Glyph::default()
            };
            Some((glyph, if follows { -1.0 } else { 0.0 }))
        }

        fn picture(&mut self, letter: u32) -> Option<(f32, f32)> {
            (letter == '@' as u32).then_some((100.0, 50.0))
        }

        fn line_width(&mut self, line: &[u8]) -> f32 {
            line.len() as f32 * 10.0
        }

        fn add_letter(&mut self, corners: &[Vertex; 6]) {
            let [x, y, ..] = corners[0].place;
            self.letters.push((x, y, corners[0].saturation == 0.0));
        }

        fn add_picture(&mut self, area: Rect) {
            self.pictures.push(area);
        }
    }

    fn page(text: &str, alignment: Alignment) -> Page {
        let style = Style {
            place: [0.0, 0.0],
            width: 100.0,
            alignment,
            top: 8.0,
            column_gap: 5.0,
            color: 0,
            spacing: Spacing {
                letters: 0.0,
                line: 20.0,
            },
        };
        let mut page = Page::default();
        draw(text.as_bytes(), &style, &mut TenPixels, &mut page);
        page
    }

    #[test]
    fn lines() {
        let left = page("ab\nc", Alignment::Left).letters;
        assert_eq!(
            left,
            [(0.0, 14.0, false), (9.0, 14.0, false), (0.0, 34.0, false)]
        );
        let right = page("ab\nc", Alignment::Right).letters;
        assert_eq!([right[0].0, right[2].0], [80.0, 90.0]);
        assert_eq!(page("ab", Alignment::Center).letters[0].0, 40.0);
        assert_eq!(page("ab", Alignment::Top).letters[0].0, 0.0);
    }

    #[test]
    fn columns_and_brackets() {
        let columns = page("a\tb\naa\tb", Alignment::Left).letters;
        assert_eq!([columns[1].0, columns[4].0], [25.0, 25.0]);
        let gray: Vec<bool> = page("a(b)c[]", Alignment::Left)
            .letters
            .iter()
            .map(|letter| letter.2)
            .collect();
        assert_eq!(gray, [false, true, true, true, false, true, true]);
    }

    #[test]
    fn pictures() {
        let page = page("@a", Alignment::Left);
        assert_eq!(page.pictures, [Rect::new(0, 7, 16, 8)]);
        assert_eq!(page.letters[0].0, 16.0);
    }

    #[test]
    fn from_the_right() {
        let turned = |text: &str| String::from_utf8(from_right(text.as_bytes())).expect("a text");
        assert_eq!(turned("abc"), "abc");
        assert_eq!(turned("a אב ג!"), "a ג בא!");
        assert_eq!(from_right(&[b'a', 0xd7]), [b'a', 0xd7]);
    }
}
