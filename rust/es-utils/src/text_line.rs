//! A text in a fixed rectangle of a component that is written in Rust: one line cut with "...", or wrapped when the
//! rectangle is high enough, as `TextComponent` did.

use crate::component::Pair;
use crate::fonts::Glow;
use crate::geometry::Transform;
use crate::image_layout::fade_text;
use crate::text_box::{has_lines, one_line, Lines};
use crate::text_drawing::Alignment;
use crate::widget::Canvas;
use crate::written::{Pen, Style, Written};

/// The height of a line, as `TextComponent` asked for it by default.
const LINE: f32 = 1.5;

struct Cache {
    written: Box<dyn Written>,
    size: Pair,
}

pub struct TextLine {
    font: Pen,
    color: u32,
    alignment: Alignment,
    text: Vec<u8>,
    width: f32,
    height: f32,
    cache: Option<Cache>,
}

impl TextLine {
    /// An empty text in a rectangle of no size yet.
    pub fn new(font: Pen, color: u32, alignment: Alignment) -> Self {
        Self {
            font,
            color,
            alignment,
            text: Vec::new(),
            width: 0.0,
            height: 0.0,
            cache: None,
        }
    }

    #[cfg(test)]
    pub(crate) fn text(&self) -> &[u8] {
        &self.text
    }

    pub fn set_text(&mut self, text: &[u8]) {
        if self.text != text {
            self.text = text.to_vec();
            self.cache = None;
        }
    }

    /// The rectangle it fits in, in pixels.
    pub fn set_box(&mut self, width: f32, height: f32) {
        if self.width != width || self.height != height {
            self.width = width;
            self.height = height;
            self.cache = None;
        }
    }

    fn build(&self, opacity: u8) -> Option<Cache> {
        if self.text.is_empty() {
            return None;
        }
        let sx = self.width as i32;
        let sy = self.height as i32;
        let line = self.font.line(LINE);
        let content = if has_lines(Lines::Auto, false, self.height, sy, line) {
            self.font.wrap(&self.text, sx as f32, 0.0)
        } else {
            let measure = |part: &[u8]| self.font.size_with(part, LINE)[0];
            one_line(&self.text, sx, true, measure).text
        };
        let style = Style {
            place: [0.0; 2],
            width: sx as f32,
            line: LINE,
            color: fade_text(self.color, opacity),
            alignment: self.alignment,
        };
        let written = self.font.write_styled(&content, &style);
        let size = written.size();
        Some(Cache { written, size })
    }

    /// Draws it in the rectangle of `parent`, starting at its corner.
    pub fn draw(&mut self, parent: &Transform, opacity: u8, canvas: &mut dyn Canvas) {
        if self.text.is_empty() || self.color & 0xFF == 0 {
            return;
        }
        if self.cache.is_none() {
            self.cache = self.build(opacity);
        }
        let Some(cache) = &mut self.cache else {
            return;
        };
        cache.written.set_color(fade_text(self.color, opacity));
        let mut matrix = *parent;
        matrix.translate([0.0, (self.height - cache.size[1]) / 2.0, 0.0]);
        canvas.set_matrix(&matrix);
        let glow = Glow {
            size: 0,
            color: 0,
            offset: [0.0; 2],
            opacity,
        };
        cache.written.draw_at(&matrix, &glow);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::written::fake::Squares;
    use std::rc::Rc;

    #[test]
    fn cuts_a_line_to_its_box() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut line = TextLine::new(font, 0xFFFF_FFFF, Alignment::Left);
        line.set_box(40.0, 10.0);
        line.set_text(b"abcdef");
        let cache = line.build(255).unwrap();
        // "a..." is one line, its height is the one of the square letters
        assert_eq!(cache.size, [40.0, 10.0]);
        // A text that fits is kept whole
        line.set_text(b"ab");
        assert_eq!(line.build(255).unwrap().size, [20.0, 10.0]);
    }

    #[test]
    fn forgets_its_cache_when_its_text_or_box_changes() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut line = TextLine::new(font, 0xFFFF_FFFF, Alignment::Left);
        line.set_box(100.0, 10.0);
        line.set_text(b"a");
        assert!(line.build(255).is_some());
        line.cache = line.build(255);
        line.set_text(b"a");
        assert!(line.cache.is_some());
        line.set_text(b"b");
        assert!(line.cache.is_none());
        line.cache = line.build(255);
        line.set_box(100.0, 10.0);
        assert!(line.cache.is_some());
        line.set_box(90.0, 10.0);
        assert!(line.cache.is_none());
    }
}
