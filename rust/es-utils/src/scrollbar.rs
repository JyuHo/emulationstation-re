//! The bar that shows how far a list is.

use crate::component::{Area, Pair};
use crate::component_state::State;
use crate::geometry::Transform;
use crate::image_layout::fade;
use crate::widget::{Canvas, Widget};
use std::any::Any;

/// How long the bar is shown, then how long it takes to disappear, in milliseconds.
const SHOWN: i32 = 1500;
const LEAVING: i32 = 350;

/// Where the bar is: on the other side, and out of the list.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Side {
    pub is_reversed: bool,
    pub is_outer: bool,
}

impl Side {
    /// As the themes write it.
    pub fn read(text: &[u8]) -> Self {
        let has = |word: &str| text.windows(word.len()).any(|part| part == word.as_bytes());
        Self {
            is_reversed: has("left") || has("top") || has("reversed"),
            is_outer: has("outer"),
        }
    }

    /// The place and the size of the bar of a list. `thickness` is a part of the screen.
    pub fn place(self, list: Area, screen: Pair, thickness: f32, is_vertical: bool) -> Area {
        const GAP: f32 = 2.0;
        let [x, y, width, height] = list;
        if !is_vertical {
            let thickness = (screen[1] * thickness) as i32 as f32;
            return [x, y + height - thickness, width, thickness];
        }
        let thickness = (screen[0] * thickness) as i32 as f32;
        let start = match (self.is_reversed, self.is_outer) {
            (true, true) => x - thickness - GAP,
            (true, false) => x,
            (false, true) => x + width + GAP,
            (false, false) => x + width - thickness,
        };
        [start, y, thickness, height]
    }
}

/// What a list shows, in pixels.
#[derive(Clone, Copy)]
#[repr(C)]
pub struct Range {
    pub end: f32,
    pub page: f32,
    pub position: f32,
}

impl Range {
    /// The start and the length of the part of the bar that moves. `side` is the one of the screen, that gives its
    /// smallest length.
    pub fn thumb(&self, length: f32, side: i32) -> Pair {
        let whole = length as i32 as f32;
        let thumb =
            ((whole * self.page / (self.end + 1.0)) as i32).max((f64::from(side) * 0.01) as i32);
        let left = self.end - self.page + 1.0;
        let start = if left > 0.0 {
            (whole - thumb as f32) * self.position / left
        } else {
            0.0
        };
        let end = (start + thumb as f32).min(length) as i32;
        [start, end as f32 - start]
    }
}

/// How long the bar stays, in milliseconds.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Showing {
    pub shown: i32,
    pub leaving: i32,
}

impl Showing {
    pub const START: Self = Self {
        shown: SHOWN,
        leaving: 0,
    };

    /// False once it has just disappeared.
    pub fn update(&mut self, elapsed: i32) -> bool {
        let mut is_visible = true;
        if self.leaving > 0 {
            self.leaving -= elapsed;
            if self.leaving <= 0 {
                self.leaving = 0;
                is_visible = false;
            }
        }
        if self.shown > 0 {
            self.shown -= elapsed;
            if self.shown <= 0 {
                self.shown = 0;
                self.leaving = LEAVING;
            }
        }
        is_visible
    }

    pub fn opacity(self) -> f32 {
        if self.leaving == 0 {
            1.0
        } else {
            self.leaving as f32 / LEAVING as f32
        }
    }
}

/// The bar itself.
pub struct Scrollbar {
    /// A theme can leave it out.
    pub is_enabled: bool,
    pub color: u32,
    pub side: Side,
    /// A part of the screen.
    pub thickness: f32,
    /// The radius of its corners, as a part of its thickness.
    pub corner: f32,
    pub start: f32,
    pub range: Range,
    is_vertical: bool,
    showing: Showing,
}

impl Default for Scrollbar {
    fn default() -> Self {
        Self {
            is_enabled: false,
            color: 0,
            side: Side {
                is_reversed: false,
                is_outer: false,
            },
            thickness: 0.008,
            corner: 0.01,
            start: 0.0,
            range: Range {
                end: 0.0,
                page: 1.0,
                position: 0.0,
            },
            is_vertical: true,
            showing: Showing {
                shown: 0,
                leaving: 0,
            },
        }
    }
}

impl Scrollbar {
    /// Puts it beside a list.
    pub fn follow(&mut self, state: &mut State, list: Area, screen: Pair, is_vertical: bool) {
        self.is_vertical = is_vertical;
        let [x, y, width, height] = self.side.place(list, screen, self.thickness, is_vertical);
        state.place.position = [x, y, 0.0];
        state.place.size = [width, height];
        state.is_moved = true;
    }

    /// The list has moved: the bar is shown for a while.
    pub fn show(&mut self, state: &mut State) {
        if self.is_enabled {
            state.place.is_visible = true;
            self.showing = Showing::START;
        }
    }

    pub fn set_position(&mut self, state: &mut State, position: f32) {
        if self.range.position != position {
            self.range.position = position;
            self.show(state);
        }
    }
}

impl Widget for Scrollbar {
    fn update(&mut self, state: &mut State, elapsed: i32) {
        if self.is_enabled && !self.showing.update(elapsed) {
            state.place.is_visible = false;
        }
    }

    fn render(&mut self, state: &State, place: &mut Transform, canvas: &mut dyn Canvas) -> bool {
        let is_whole = self.start == self.range.end || self.range.page >= self.range.end;
        let size = state.place.size;
        if !self.is_enabled || is_whole || self.color == 0 || !canvas.shows(place, size) {
            return false;
        }
        canvas.set_matrix(place);

        let [width, height] = size;
        let [screen_width, screen_height] = canvas.screen().map(|side| side as i32);
        let (area, thickness) = if self.is_vertical {
            let [start, length] = self.range.thumb(height, screen_width);
            ([0.0, start, width, length], width)
        } else {
            let [start, length] = self.range.thumb(width, screen_height);
            ([start, 0.0, length, height], height)
        };
        let color = fade(self.color, self.showing.opacity());
        let radius = thickness * self.corner;
        // The width, for a horizontal bar too
        if self.corner == 0.0 || width < radius / 2.0 {
            canvas.rect(area, color);
        } else {
            canvas.round_rect(area, radius, color);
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

    #[test]
    fn beside_a_list() {
        let place = |text: &str, vertical| {
            Side::read(text.as_bytes()).place(
                [10.0, 20.0, 100.0, 50.0],
                [1000.0, 500.0],
                0.01,
                vertical,
            )
        };
        assert_eq!(place("", true), [100.0, 20.0, 10.0, 50.0]);
        assert_eq!(place("outer", true), [112.0, 20.0, 10.0, 50.0]);
        assert_eq!(place("innerleft", true), [10.0, 20.0, 10.0, 50.0]);
        assert_eq!(place("outerleft", true), [-2.0, 20.0, 10.0, 50.0]);
        assert_eq!(place("", false), [10.0, 65.0, 100.0, 5.0]);
    }

    #[test]
    fn follows_the_list() {
        let at = |position| Range {
            end: 399.0,
            page: 100.0,
            position,
        };
        assert_eq!(at(0.0).thumb(200.0, 1000), [0.0, 50.0]);
        assert_eq!(at(300.0).thumb(200.0, 1000), [150.0, 50.0]);
        assert_eq!(at(0.0).thumb(200.0, 9000), [0.0, 90.0]);
    }

    #[test]
    fn disappears() {
        let mut showing = Showing::START;
        assert!(showing.update(1499) && showing.opacity() == 1.0);
        assert!(showing.update(1) && showing.leaving == 350);
        assert!(showing.update(175) && showing.opacity() == 0.5);
        assert!(!showing.update(175) && showing.update(16));
    }

    #[test]
    fn shown_when_the_list_moves() {
        let (mut bar, mut state) = (Scrollbar::default(), State::default());
        state.place.is_visible = false;
        bar.set_position(&mut state, 10.0);
        assert!(!state.place.is_visible, "it is not in the theme");

        bar.is_enabled = true;
        bar.set_position(&mut state, 10.0);
        assert!(!state.place.is_visible, "the list has not moved");
        bar.set_position(&mut state, 20.0);
        assert!(state.place.is_visible);
        bar.update(&mut state, 1500);
        assert!(state.place.is_visible);
        bar.update(&mut state, 350);
        assert!(!state.place.is_visible);
    }
}
