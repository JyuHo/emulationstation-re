//! The box that says that something is being done: a frame, a turning picture and a text.

use crate::animated_image::AnimatedImage;
use crate::component::Pair;
use crate::component_state::State;
use crate::fonts::Glow;
use crate::geometry::Transform;
use crate::image_layout::fade_text;
use crate::parts::Border;
use crate::shown::Library;
use crate::text_box::{has_lines, one_line, Lines};
use crate::text_drawing::Alignment;
use crate::widget::{Canvas, Widget};
use crate::written::{Pen, Style, Written};
use std::any::Any;
use std::rc::Rc;

/// The height of a line of the text, as `BusyComponent` asked it.
const LINE: f32 = 1.2;

const FRAMES: [(&[u8], i32); 4] = [
    (b":/busy_0.svg", 300),
    (b":/busy_1.svg", 300),
    (b":/busy_2.svg", 300),
    (b":/busy_3.svg", 300),
];

/// What the theme gives to the busy box.
pub struct Look {
    pub background_path: Vec<u8>,
    pub edge_color: u32,
    pub center_color: u32,
    pub corner: Pair,
    pub text_color: u32,
}

struct Cache {
    written: Box<dyn Written>,
    size: Pair,
}

/// The text of the box, laid out as `TextComponent` did.
struct BusyText {
    font: Pen,
    text: Vec<u8>,
    lines: Lines,
    line_spacing: f32,
    auto_x: bool,
    auto_y: bool,
    size: Pair,
    cache: Option<Cache>,
}

impl BusyText {
    fn new(font: Pen, text: &[u8]) -> Self {
        let size = font.size_with(text, LINE);
        Self {
            font,
            text: text.to_vec(),
            lines: Lines::Auto,
            line_spacing: LINE,
            auto_x: true,
            auto_y: true,
            size,
            cache: None,
        }
    }

    fn on_text_changed(&mut self) {
        self.cache = None;
        if self.auto_x {
            let mut shown = &self.text[..];
            if self.lines == Lines::One {
                if let Some(end) = shown.iter().position(|byte| *byte == b'\n') {
                    shown = &shown[..end];
                }
            }
            self.size = self.font.size_with(shown, self.line_spacing);
        } else if self.auto_y {
            if self.lines == Lines::One {
                self.size[1] = self.font.line(1.5);
            } else {
                let wrapped = self.font.wrap(&self.text, self.size[0], 0.0);
                self.size[1] = self.font.size_with(&wrapped, self.line_spacing)[1];
            }
        }
    }

    fn set_lines(&mut self, lines: Lines) {
        if self.lines == lines {
            return;
        }
        self.lines = lines;
        self.on_text_changed();
    }

    fn set_text(&mut self, text: &[u8]) {
        if self.text == text {
            return;
        }
        self.text = text.to_vec();
        self.on_text_changed();
    }

    fn set_size(&mut self, width: f32, height: f32) {
        self.size = [width, height];
        self.auto_x = width == 0.0;
        self.auto_y = height == 0.0;
        self.on_text_changed();
    }

    /// The text that is drawn: one line, cut if needed, or wrapped.
    fn content(&self) -> Option<Vec<u8>> {
        if self.text.is_empty() {
            return None;
        }
        let sx = self.size[0] as i32;
        let sy = self.size[1] as i32;
        let line_height = self.font.line(self.line_spacing);
        if !has_lines(self.lines, false, self.size[1], sy, line_height) {
            let measure = |part: &[u8]| self.font.size_with(part, self.line_spacing)[0];
            Some(one_line(&self.text, sx, true, measure).text)
        } else {
            Some(self.font.wrap(&self.text, sx as f32, 0.0))
        }
    }

    fn build_cache(&mut self, color: u32) {
        if self.cache.is_some() {
            return;
        }
        let Some(content) = self.content() else {
            return;
        };
        let sx = self.size[0] as i32;
        let style = Style {
            place: [0.0; 2],
            width: sx as f32,
            line: self.line_spacing,
            color,
            alignment: Alignment::Left,
        };
        let written = self.font.write_styled(&content, &style);
        let size = written.size();
        self.cache = Some(Cache { written, size });
    }
}

#[derive(Clone, Copy)]
struct Layout {
    animation: Pair,
    text: Pair,
}

pub struct BusyWidget {
    library: Rc<dyn Library>,
    font: Pen,
    text_color: u32,
    corner: Pair,
    background: Border,
    background_visible: bool,
    animation: AnimatedImage,
    fixed_width: f32,
    body: BusyText,
    layout: Option<Layout>,
    layout_size: Option<Pair>,
}

impl BusyWidget {
    pub fn new(library: Rc<dyn Library>, font: Pen, text: &[u8], look: Look) -> Self {
        let mut background = Border::new(Rc::clone(&library), look.corner);
        background.configure(
            &look.background_path,
            look.edge_color,
            look.center_color,
            true,
        );
        let mut animation = AnimatedImage::new(Rc::clone(&library));
        animation.load(FRAMES.iter().map(|(path, time)| (*path, *time)), true);
        Self {
            library,
            font: font.clone(),
            text_color: look.text_color,
            corner: look.corner,
            background,
            background_visible: true,
            animation,
            fixed_width: 0.0,
            body: BusyText::new(font, text),
            layout: None,
            layout_size: None,
        }
    }

    pub fn set_text(&mut self, text: &[u8]) {
        let mode = if text.contains(&b'\r') {
            Lines::Several
        } else {
            Lines::One
        };
        self.body.set_lines(mode);
        self.body.set_text(text);
    }

    pub fn set_fixed_width(&mut self, width: f32) {
        self.fixed_width = width;
    }

    pub fn set_background_visible(&mut self, is_visible: bool) {
        self.background_visible = is_visible;
    }

    /// Lays the box out in a component of this size.
    pub fn fit(&mut self, size: Pair) {
        if size[0] == 0.0 || size[1] == 0.0 {
            return;
        }
        let spacer = 0.01 * self.library.screen()[0];
        let letter_height = self.font.letter_height();
        let is_multiline = self.body.text.contains(&b'\r');
        let mut text_height = letter_height;
        if self.fixed_width > 0.0 {
            if is_multiline {
                self.body.set_size(self.fixed_width, 0.0);
                text_height = self.body.size[1] - 16.0;
            } else {
                self.body.set_size(self.fixed_width, letter_height);
            }
        } else if is_multiline {
            text_height = self.body.size[1] - 16.0;
        } else {
            self.body.set_size(0.0, letter_height);
        }
        let text_width = self.body.size[0] + 4.0;

        let free_x = size[0] - (letter_height + spacer + text_width);
        let column = free_x / 2.0;
        let free_y = size[1] - text_height;
        let row = free_y / 2.0;

        let animation = [column, row];
        let text_cell_x = column + letter_height + spacer;
        let text_x = text_cell_x + (text_width - self.body.size[0]) / 2.0;
        let text_y = row + (text_height - self.body.size[1]) / 2.0;
        let text = [text_x, text_y];

        let content_width = letter_height + spacer + text_width;
        let content_height = text_height + 2.0;
        self.background.fit([
            column - self.corner[0],
            row - self.corner[1],
            content_width + 2.0 * self.corner[0],
            content_height + 2.0 * self.corner[1],
        ]);
        self.animation.set_max_size([letter_height, text_height]);
        self.layout = Some(Layout { animation, text });
        self.layout_size = Some(size);
    }
}

impl Widget for BusyWidget {
    fn update(&mut self, _state: &mut State, elapsed: i32) {
        self.animation.advance(elapsed);
    }

    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        if state.place.size[0] != 0.0
            && state.place.size[1] != 0.0
            && self.layout_size != Some(state.place.size)
        {
            self.fit(state.place.size);
        }
        let Some(layout) = self.layout else {
            return false;
        };
        let opacity = state.seen_opacity();
        if self.background_visible {
            self.background.render(place, opacity, canvas);
        }

        let mut animated_place = *place;
        animated_place.translate([layout.animation[0], layout.animation[1], 0.0]);
        // The frames of the animation keep their own opacity, as before.
        self.animation.render_at(&animated_place, 255, canvas);

        if self.text_color & 0xFF != 0 {
            self.body.build_cache(self.text_color);
            if let Some(cache) = &mut self.body.cache {
                let start_y = (self.body.size[1] - cache.size[1]) / 2.0;
                cache.written.set_color(fade_text(self.text_color, opacity));
                let mut matrix = *place;
                matrix.translate([layout.text[0], layout.text[1] + start_y, 0.0]);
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
        true
    }

    fn as_any(&mut self) -> &mut dyn Any {
        self
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::shown::fake::library;
    use crate::written::fake::Squares;

    fn look() -> Look {
        Look {
            background_path: b":/frame.png".to_vec(),
            edge_color: 0xFFFF_FFFF,
            center_color: 0xCCCC_CCFF,
            corner: [16.0; 2],
            text_color: 0xFFFF_FFFF,
        }
    }

    #[test]
    fn lays_out_the_box() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut busy = BusyWidget::new(library(), font, b"WORKING...", look());
        busy.fit([800.0, 600.0]);
        let layout = busy.layout.as_ref().unwrap();
        assert!(layout.animation[0] > 0.0 && layout.animation[1] > 0.0);
        assert!(layout.text[0] > layout.animation[0]);

        busy.set_text(b"two\r\nlines");
        busy.fit([800.0, 600.0]);
        let layout = busy.layout.as_ref().unwrap();
        assert!(layout.animation[1] >= 0.0);
        assert!(busy.layout_size == Some([800.0, 600.0]));
    }

    #[test]
    fn follows_its_fixed_width() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut busy = BusyWidget::new(library(), font, b"short", look());
        busy.fit([800.0, 600.0]);
        let x = busy.layout.as_ref().unwrap().text[0];
        busy.set_text(b"a\r\nlonger message");
        busy.set_fixed_width(200.0);
        busy.fit([800.0, 600.0]);
        let layout = busy.layout.as_ref().unwrap();
        assert!(layout.text[0] != x);
        assert_eq!(busy.body.size[0], 200.0);
    }
}
