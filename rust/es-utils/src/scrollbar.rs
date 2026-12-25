//! The bar that shows how far a list is.

use crate::component::{Area, Pair};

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
}
