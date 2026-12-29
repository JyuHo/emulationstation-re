//! The texts that the components write themselves, such as the one of a button. Several of them can use the same font.

use crate::component::Pair;
use crate::fonts::Glow;
use crate::geometry::Transform;
use crate::text_drawing::Alignment;
use std::rc::Rc;

/// How a text is written, for the components that need more than a place and a color.
#[derive(Clone, Copy, Debug)]
pub struct Style {
    pub place: Pair,
    /// The width of the lines, or 0 if they are not aligned.
    pub width: f32,
    pub line: f32,
    pub color: u32,
    pub alignment: Alignment,
}

pub trait Font {
    /// The width and the height of a text.
    fn size(&self, text: &[u8]) -> Pair;
    /// The width and the height of a text with another height of line.
    fn size_with(&self, text: &[u8], _line: f32) -> Pair {
        self.size(text)
    }
    /// The height of a line, from the height of its letters.
    fn line(&self, spacing: f32) -> f32 {
        self.letter_height() * spacing
    }
    /// The height of a large letter.
    fn letter_height(&self) -> f32;
    /// The text with a new line wherever it has to be cut to fit `width`.
    fn wrap(&self, text: &[u8], _width: f32, _letters: f32) -> Vec<u8> {
        text.to_vec()
    }
    /// Writes a text once, to draw it many times. `place` is counted from the matrix it is drawn with.
    fn write(&self, text: &[u8], place: Pair, color: u32) -> Box<dyn Written>;
    /// Writes a text with its alignment and its width.
    fn write_styled(&self, text: &[u8], style: &Style) -> Box<dyn Written> {
        self.write(text, style.place, style.color)
    }
}

pub type Pen = Rc<dyn Font>;

pub trait Written {
    fn size(&self) -> Pair;
    fn set_color(&mut self, color: u32);
    /// From the last matrix of the canvas.
    fn draw(&mut self);
    /// At this place, with a glow around the letters if `glow` asks for one.
    fn draw_at(&mut self, _place: &Transform, _glow: &Glow) {
        self.draw();
    }
}

#[cfg(test)]
pub mod fake {
    use super::*;

    /// Each letter is a square.
    pub struct Squares(pub f32);

    struct Line(Pair);

    impl Font for Squares {
        fn size(&self, text: &[u8]) -> Pair {
            [text.len() as f32 * self.0, self.0]
        }

        fn letter_height(&self) -> f32 {
            self.0 / 2.0
        }

        fn line(&self, spacing: f32) -> f32 {
            self.0 * spacing
        }

        fn write(&self, text: &[u8], _place: Pair, _color: u32) -> Box<dyn Written> {
            Box::new(Line(self.size(text)))
        }
    }

    impl Written for Line {
        fn size(&self) -> Pair {
            self.0
        }

        fn set_color(&mut self, _color: u32) {}

        fn draw(&mut self) {}
    }
}
