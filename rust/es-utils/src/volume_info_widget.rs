//! The volume box: a frame, the percentage and the bar, at the left of the screen.

use crate::component::Pair;
use crate::component_state::State;
use crate::geometry::Transform;
use crate::parts::Border;
use crate::shown::Library;
use crate::text_drawing::Alignment;
use crate::text_line::TextLine;
use crate::widget::{Canvas, Widget};
use crate::written::Pen;
use std::any::Any;
use std::rc::Rc;

const FRAME_MARGIN: f32 = -32.0;

/// What the theme gives to the volume box.
pub struct Look {
    pub background_path: Vec<u8>,
    pub edge_color: u32,
    pub center_color: u32,
    pub corner: Pair,
    pub text_color: u32,
    pub small_color: u32,
    pub is_small_screen: bool,
}

pub struct VolumeInfoWidget {
    background: Border,
    label: TextLine,
    padding: f32,
    padding_bar: f32,
    label_height: f32,
    label_y: f32,
    full: Pair,
    text_color: u32,
    small_color: u32,
    level: i32,
}

impl VolumeInfoWidget {
    pub fn new(library: Rc<dyn Library>, font: Pen, look: &Look) -> Self {
        let screen = library.screen();
        let padding = screen[0] * 0.006;
        let padding_bar = if look.is_small_screen {
            screen[0] * 0.02
        } else {
            screen[0] * 0.006
        };
        let text_size = font.size(b"100%");
        let full_width = 2.0 * padding + text_size[0];
        let full = [full_width, full_width * 2.5];
        // An integer in the old code
        let label_height = (text_size[1] + padding) as i32 as f32;

        let mut background = Border::new(Rc::clone(&library), look.corner);
        background.configure(
            &look.background_path,
            look.edge_color,
            look.center_color,
            false,
        );
        background.fit_inside(full, [0.0; 2], [FRAME_MARGIN; 2]);

        let mut label = TextLine::new(font, look.text_color, Alignment::Center);
        label.set_box(full[0], label_height);

        Self {
            background,
            label,
            padding,
            padding_bar,
            label_height,
            label_y: full[1] - label_height,
            full,
            text_color: look.text_color,
            small_color: look.small_color,
            level: -1,
        }
    }

    pub fn size(&self) -> Pair {
        self.full
    }

    pub fn set_level(&mut self, level: i32) {
        self.level = level;
        let text = if level == 0 {
            b"X".to_vec()
        } else {
            format!("{level}%").into_bytes()
        };
        self.label.set_text(&text);
    }
}

impl Widget for VolumeInfoWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let opacity = state.seen_opacity();
        self.background.render(place, opacity, canvas);

        let mut label_place = *place;
        label_place.translate([0.0, self.label_y, 0.0]);
        self.label.draw(&label_place, opacity, canvas);

        canvas.set_matrix(place);
        let [width, height] = state.place.size;
        let x = self.padding + self.padding_bar;
        let y = self.padding * 2.0;
        let w = width - 2.0 * self.padding - 2.0 * self.padding_bar;
        let h = height - self.label_height - self.padding - self.padding;
        canvas.rect(
            [x, y, w, h],
            (self.text_color & 0xFFFF_FF00) | (u32::from(opacity) / 2),
        );
        let level_height = (h * self.level as f32) / 100.0;
        canvas.rect(
            [x, y + h - level_height, w, level_height],
            (self.small_color & 0xFFFF_FF00) | u32::from(opacity),
        );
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
            small_color: 0x7777_77FF,
            is_small_screen: false,
        }
    }

    #[test]
    fn has_the_size_of_the_old_box() {
        let font: Pen = Rc::new(Squares(10.0));
        let widget = VolumeInfoWidget::new(library(), font, &look());
        // 1280 * 0.006 on both sides, and "100%" is 4 squares of 10
        let width = 2.0 * (1280.0 * 0.006) + 40.0;
        assert_eq!(widget.size(), [width, width * 2.5]);
        assert_eq!(widget.padding_bar, 1280.0 * 0.006);

        let mut small = look();
        small.is_small_screen = true;
        let widget = VolumeInfoWidget::new(library(), Rc::new(Squares(10.0)), &small);
        assert_eq!(widget.padding_bar, 1280.0 * 0.02);
    }

    #[test]
    fn shows_the_percentage() {
        let font: Pen = Rc::new(Squares(10.0));
        let mut widget = VolumeInfoWidget::new(library(), font, &look());
        assert_eq!(widget.level, -1);
        widget.set_level(0);
        assert_eq!(widget.level, 0);
        assert_eq!(widget.label.text(), b"X");
        widget.set_level(42);
        assert_eq!(widget.label.text(), b"42%");
    }
}
