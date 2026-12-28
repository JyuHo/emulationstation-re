//! The texts that the components write themselves, such as the one of a button. Several of them can use the same font.

use crate::component::Pair;
use std::rc::Rc;

pub trait Font {
    /// The width and the height of a text.
    fn size(&self, text: &[u8]) -> Pair;
    /// Writes a text once, to draw it many times. `place` is counted from the matrix it is drawn with.
    fn write(&self, text: &[u8], place: Pair, color: u32) -> Box<dyn Written>;
}

pub type Pen = Rc<dyn Font>;

pub trait Written {
    fn size(&self) -> Pair;
    fn set_color(&mut self, color: u32);
    /// From the last matrix of the canvas.
    fn draw(&mut self);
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
