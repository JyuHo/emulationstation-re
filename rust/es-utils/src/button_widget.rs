//! A button of the windows and the menus: a frame with a text.

use crate::component::{seen_color, Pair};
use crate::component_state::State;
use crate::geometry::Transform;
use crate::parts::Border;
use crate::shown::Library;
use crate::widget::{Canvas, Widget};
use crate::written::{Pen, Written};
use std::any::Any;
use std::rc::Rc;

/// What the theme gives. The colors are the usual one, then the one of the button that is selected.
pub struct Look {
    pub path: Vec<u8>,
    pub filled_path: Vec<u8>,
    pub corner: Pair,
    pub text: [u32; 2],
    pub back: [u32; 2],
}

/// For a button that does nothing.
const UNUSABLE: (&[u8], u32) = (b":/button_filled.png", 0x7700_00FF);
/// Instead of the frame, for a button that only has one when it is selected.
const PLAIN: u32 = 0x6060_6025;
const UNDER_MOUSE: u32 = 0xFFFF_FF10;
const PRESSED: u32 = 0x0000_0010;

pub struct ButtonWidget {
    look: Look,
    font: Pen,
    frame: Border,
    text: Box<dyn Written>,
    library: Rc<dyn Library>,
    pub is_selected: bool,
    pub is_usable: bool,
    /// Its own color, instead of the one of the theme.
    pub color: Option<u32>,
    /// Even when it is not selected.
    pub has_frame: bool,
    /// By the mouse.
    pub is_pressed: bool,
}

impl ButtonWidget {
    pub fn new(library: Rc<dyn Library>, look: Look, font: Pen, is_usable: bool) -> Self {
        let mut button = Self {
            frame: Border::new(Rc::clone(&library), look.corner),
            text: font.write(b"", [0.0; 2], 0),
            look,
            font,
            library,
            is_selected: false,
            is_usable,
            color: None,
            has_frame: true,
            is_pressed: false,
        };
        button.update();
        button
    }

    /// Returns the size of the button.
    pub fn set_text(&mut self, text: &[u8]) -> Pair {
        self.text = self.font.write(text, [0.0; 2], self.look.text[0]);
        // In whole pixels
        let around = ((f64::from(self.library.screen()[0]) * 0.014) as i32).max(12) as f32;
        // All the usual ones have the same size
        let least = self.font.size(b"DELETE")[0];
        let [width, height] = self.text.size();
        [width.max(least) + around, height]
    }

    /// When its size or its padding changes.
    pub fn fit(&mut self, state: &State) {
        let [width, height] = state.place.size;
        let [left, top, right, bottom] = state.place.padding;
        self.frame
            .fit([left, top, width - left - right, height - top - bottom]);
    }

    /// After a change of what chooses the frame.
    pub fn update(&mut self) {
        let look = &self.look;
        let selected = usize::from(self.is_selected);
        let (path, color) = match self.color {
            _ if !self.is_usable => UNUSABLE,
            Some(color) => (&look.filled_path[..], color),
            None if self.is_selected => (&look.filled_path[..], look.back[selected]),
            None => (&look.path[..], look.back[selected]),
        };
        self.frame.show(path, color);
    }
}

impl Widget for ButtonWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let opacity = state.seen_opacity();
        let [width, height] = state.place.size;
        if self.has_frame || self.is_selected {
            self.frame.render(place, opacity, canvas);
        } else {
            let [left, top, right, bottom] = state.place.padding;
            let area = [left, top, width - left - right, height - top - bottom];
            canvas.set_matrix(place);
            canvas.rect(area, PLAIN);
        }
        if state.is_under_mouse {
            let color = if self.is_pressed {
                PRESSED
            } else {
                UNDER_MOUSE
            };
            canvas.set_matrix(place);
            canvas.rect([0.0, 0.0, width, height], color);
        }

        let size = self.text.size();
        let mut middle = *place;
        middle.translate([(width - size[0]) / 2.0, (height - size[1]) / 2.0, 0.0]);
        canvas.set_matrix(&middle);
        let color = self.look.text[usize::from(self.is_selected)];
        self.text.set_color(seen_color(color, opacity));
        self.text.draw();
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

    #[test]
    fn size_of_a_button() {
        let look = Look {
            path: b":/button.png".to_vec(),
            filled_path: b":/button_filled.png".to_vec(),
            corner: [16.0; 2],
            text: [0xFF; 2],
            back: [0xFF; 2],
        };
        let mut button = ButtonWidget::new(library(), look, Rc::new(Squares(10.0)), true);
        // 0.014 of the screen on its sides
        assert_eq!(button.set_text(b"OK"), [77.0, 10.0]);
        assert_eq!(button.set_text(b"SAVE THIS"), [107.0, 10.0]);
    }
}
