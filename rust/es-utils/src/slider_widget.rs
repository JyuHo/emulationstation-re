//! A slider of the menus (see [`slider`](crate::slider)): a line, a knob on it, and the value on the right.

use crate::component::{seen_color, Area, Pair};
use crate::component_state::State;
use crate::geometry::Transform;
use crate::parts::Image;
use crate::shown::Library;
use crate::slider::Slider;
use crate::widget::{Canvas, Widget};
use crate::written::{Pen, Written};
use std::any::Any;
use std::rc::Rc;

/// When a button is kept: the milliseconds before the value goes on, then between two steps.
const DELAY: i32 = 500;
const PERIOD: i32 = 40;

/// Between the line and the value.
const GAP: f32 = 4.0;
const THICKNESS: f32 = 2.0;

struct Value {
    text: Box<dyn Written>,
    /// The one of the largest value: the line does not move.
    width: f32,
}

pub struct SliderWidget {
    pub slider: Slider,
    suffix: Vec<u8>,
    color: u32,
    knob: Image,
    font: Option<Pen>,
    value: Option<Value>,
    /// The side of the button that is kept.
    kept: Option<bool>,
    waited: i32,
}

impl SliderWidget {
    pub fn new(
        library: Rc<dyn Library>,
        slider: Slider,
        suffix: &[u8],
        knob: &[u8],
        color: u32,
    ) -> Self {
        let mut image = Image::new(library);
        image.show(knob);
        image.set_color(color);
        Self {
            slider,
            suffix: suffix.to_vec(),
            color,
            knob: image,
            font: None,
            value: None,
            kept: None,
            waited: 0,
        }
    }

    /// When its size changes. `font`: in the size of the slider.
    pub fn fit(&mut self, size: Pair, font: Pen) {
        self.font = Some(font);
        self.knob.resize([0.0, size[1] * 0.7]);
        self.write(size);
    }

    pub fn set_color(&mut self, color: u32) {
        self.color = color;
        self.knob.set_color(color);
    }

    /// The value as it is shown.
    pub fn text(&self) -> Vec<u8> {
        self.slider.text(self.slider.value, &self.suffix)
    }

    fn write(&mut self, size: Pair) {
        let Some(font) = &self.font else {
            return;
        };
        let text = if self.slider.is_auto() {
            b"Auto".to_vec()
        } else {
            self.text()
        };
        let [width, height] = font.size(&self.slider.text(self.slider.max, &self.suffix));
        let place = [size[0] - width, (size[1] - height) / 2.0];
        let text = font.write(&text, place, self.color);
        self.value = Some(Value { text, width });
    }

    /// False if it is the same value.
    pub fn set(&mut self, state: &State, value: f32) -> bool {
        let is_changed = self.slider.set(value);
        if is_changed {
            self.write(state.place.size);
        }
        is_changed
    }

    /// Leaves the value to the emulator, or not any more.
    pub fn set_auto(&mut self, state: &State, is_auto: bool) {
        let slider = &mut self.slider;
        let auto = slider.min - slider.step;
        if is_auto {
            slider.value = auto;
        } else if slider.value == auto {
            slider.value = slider.min;
        }
        self.write(state.place.size);
    }

    /// The button is pressed. None if there is nothing on this side, or whether the value changed.
    pub fn press(&mut self, state: &State, is_right: bool) -> Option<bool> {
        self.release();
        if self.slider.is_auto() && !is_right {
            return None;
        }
        self.kept = Some(is_right);
        Some(self.set(state, self.slider.moved(is_right)))
    }

    pub fn release(&mut self) {
        self.kept = None;
        self.waited = -DELAY;
    }

    /// Moves the value while a button is kept. It stops at each change and returns true: call it again with 0.
    pub fn elapse(&mut self, state: &State, elapsed: i32) -> bool {
        let Some(is_right) = self.kept else {
            return false;
        };
        self.waited += elapsed;
        while self.waited >= PERIOD {
            self.waited -= PERIOD;
            if self.set(state, self.slider.repeated(is_right)) {
                return true;
            }
        }
        false
    }

    fn line(&self, state: &State) -> f32 {
        let value = self.value.as_ref().map_or(0.0, |value| value.width + GAP);
        state.place.size[0] - self.knob.size()[0] - value
    }

    /// The pointer is at this place, from the left of the slider. False if the value is the same.
    pub fn drag(&mut self, state: &State, x: i32) -> bool {
        let line = self.line(state);
        line != 0.0 && self.set(state, self.slider.at(x, line))
    }

    fn middle_of_knob(&self, state: &State) -> Pair {
        let place = self.slider.place(self.line(state));
        [place, state.place.size[1] / 2.0]
    }

    /// Where the knob is. None if there is none: the value is left to the emulator.
    pub fn knob(&self, state: &State) -> Option<Area> {
        if self.slider.is_auto() {
            return None;
        }
        let [x, y] = self.middle_of_knob(state);
        let [width, height] = self.knob.size();
        Some([x - width / 2.0, y - height / 2.0, width, height])
    }
}

impl Widget for SliderWidget {
    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let size = state.place.size;
        if !canvas.shows(place, size) {
            return false;
        }
        let opacity = state.seen_opacity();
        let color = seen_color(self.color, opacity);
        canvas.set_matrix(place);
        if let Some(value) = &mut self.value {
            value.text.set_color(color);
            value.text.draw();
        }
        self.knob.arrive();
        let top = size[1] / 2.0 - THICKNESS / 2.0;
        let line = [self.knob.size()[0] / 2.0, top, self.line(state), THICKNESS];
        canvas.rect(line, color);
        if !self.slider.is_auto() {
            self.knob.set_middle(self.middle_of_knob(state));
            self.knob.render(place, opacity, canvas);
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

    fn widget(has_auto: bool) -> (SliderWidget, State) {
        let slider = Slider {
            min: 0.0,
            max: 10.0,
            step: 1.0,
            value: 5.0,
            has_auto,
        };
        let mut state = State::default();
        state.place.size = [200.0, 20.0];
        let mut widget = SliderWidget::new(library(), slider, b"%", b"", 0xFF);
        widget.fit(state.place.size, Rc::new(Squares(10.0)));
        (widget, state)
    }

    #[test]
    fn a_button_that_is_kept() {
        let (mut widget, state) = widget(true);
        assert!(!widget.elapse(&state, 1000));
        assert_eq!(widget.press(&state, true), Some(true));
        assert!(!widget.elapse(&state, 539));
        assert!(widget.elapse(&state, 41) && widget.elapse(&state, 0));
        assert!(!widget.elapse(&state, 0));
        assert_eq!(widget.slider.value, 8.0);
        // It stops at the end
        let steps = (0..9).filter(|_| widget.elapse(&state, 40)).count();
        assert_eq!((steps, widget.slider.value), (2, 10.0));
        widget.release();
        assert!(!widget.elapse(&state, 1000));
    }

    #[test]
    fn left_to_the_emulator() {
        let (mut widget, state) = widget(true);
        widget.set_auto(&state, true);
        assert!(widget.slider.is_auto() && widget.knob(&state).is_none());
        assert_eq!(widget.press(&state, false), None);
        widget.set_auto(&state, false);
        assert_eq!(widget.slider.value, 0.0);
        assert_eq!(widget.press(&state, false), Some(true));
        assert!(widget.slider.is_auto());
    }

    #[test]
    fn the_mouse() {
        let (mut widget, state) = widget(false);
        // The line is 200 pixels, without "10%" and the gap
        assert_eq!(widget.knob(&state), Some([83.0, 3.0, 0.0, 14.0]));
        assert!(!widget.drag(&state, 83) && widget.drag(&state, 500));
        assert_eq!(widget.slider.value, 10.0);
        assert!(widget.drag(&state, -5));
        assert_eq!(widget.slider.value, 0.0);
    }
}
