//! What scrolls by itself in a box: the time before it starts, its speed, the bounds of its content and the reset
//! at the end.

use crate::component::Pair;

const AUTO_SCROLL_RESET_DELAY: i32 = 6000;
const AUTO_SCROLL_DELAY: i32 = 6000;
const AUTO_SCROLL_SPEED: i32 = 150;

/// Where a child is and how big it is.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Child {
    pub position: Pair,
    pub size: Pair,
}

/// The size of all the children: the furthest corner that they reach, or 0.
pub fn content_size(children: &[Child]) -> Pair {
    let mut max = [0.0; 2];
    for child in children {
        let bottom_right = [
            child.size[0] + child.position[0],
            child.size[1] + child.position[1],
        ];
        for (axis, corner) in bottom_right.into_iter().enumerate() {
            if corner > max[axis] {
                max[axis] = corner;
            }
        }
    }
    max
}

/// The position of the content that is shown, as the old component kept it.
#[derive(Clone, Debug, Default)]
pub struct Scrollable {
    pub position: Pair,
    pub direction: Pair,
    auto_scroll_delay: i32,
    auto_scroll_speed: i32,
    auto_scroll_accumulator: i32,
    pub at_end: bool,
    auto_scroll_reset_accumulator: i32,
}

impl Scrollable {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn set_auto_scroll(&mut self, auto_scroll: bool) {
        if auto_scroll {
            self.direction = [0.0, 1.0];
            self.auto_scroll_delay = AUTO_SCROLL_DELAY;
            self.auto_scroll_speed = AUTO_SCROLL_SPEED;
            self.reset();
        } else {
            self.direction = [0.0, 0.0];
            self.auto_scroll_delay = 0;
            self.auto_scroll_speed = 0;
            self.auto_scroll_accumulator = 0;
        }
    }

    pub fn reset(&mut self) {
        self.position = [0.0, 0.0];
        self.auto_scroll_reset_accumulator = 0;
        self.auto_scroll_accumulator = -self.auto_scroll_delay + self.auto_scroll_speed;
        self.at_end = false;
    }

    pub fn update(&mut self, delta_time: i32, size: Pair, children: &[Child]) {
        if self.auto_scroll_speed != 0 {
            self.auto_scroll_accumulator = self.auto_scroll_accumulator.wrapping_add(delta_time);

            // Moving one step every `auto_scroll_speed` milliseconds.
            while self.auto_scroll_accumulator >= self.auto_scroll_speed {
                self.position = [
                    self.position[0] + self.direction[0],
                    self.position[1] + self.direction[1],
                ];
                self.auto_scroll_accumulator = self
                    .auto_scroll_accumulator
                    .wrapping_sub(self.auto_scroll_speed);
            }
        }

        // Keep the content inside its box.
        if self.position[0] < 0.0 {
            self.position[0] = 0.0;
        }
        if self.position[1] < 0.0 {
            self.position[1] = 0.0;
        }

        let content = content_size(children);
        if self.position[0] + size[0] > content[0] {
            self.position[0] = content[0] - size[0];
            self.at_end = true;
        }
        if content[1] < size[1] {
            self.position[1] = 0.0;
        } else if self.position[1] + size[1] > content[1] {
            self.position[1] = content[1] - size[1];
            self.at_end = true;
        }

        if self.at_end {
            self.auto_scroll_reset_accumulator =
                self.auto_scroll_reset_accumulator.wrapping_add(delta_time);
            if self.auto_scroll_reset_accumulator >= AUTO_SCROLL_RESET_DELAY {
                self.reset();
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn child(x: f32, y: f32, width: f32, height: f32) -> Child {
        Child {
            position: [x, y],
            size: [width, height],
        }
    }

    #[test]
    fn measures_the_furthest_child() {
        assert_eq!(content_size(&[]), [0.0, 0.0]);
        assert_eq!(
            content_size(&[child(-100.0, -50.0, 10.0, 20.0)]),
            [0.0, 0.0]
        );
        assert_eq!(
            content_size(&[child(10.0, 20.0, 30.0, 40.0), child(-5.0, 60.0, 80.0, 10.0),]),
            [75.0, 70.0]
        );
    }

    #[test]
    fn waits_then_scrolls_by_steps() {
        let mut scrollable = Scrollable::new();
        let children = [child(0.0, 0.0, 100.0, 2000.0)];
        let size = [100.0, 500.0];
        scrollable.set_auto_scroll(true);
        assert_eq!(scrollable.direction, [0.0, 1.0]);
        assert_eq!(scrollable.auto_scroll_delay, 6000);
        assert_eq!(scrollable.auto_scroll_speed, 150);
        assert_eq!(scrollable.auto_scroll_accumulator, -5850);

        scrollable.update(5850, size, &children);
        assert_eq!(scrollable.position, [0.0, 0.0]);
        scrollable.update(149, size, &children);
        assert_eq!(scrollable.position, [0.0, 0.0]);
        scrollable.update(1, size, &children);
        assert_eq!(scrollable.position, [0.0, 1.0]);
        scrollable.update(450, size, &children);
        assert_eq!(scrollable.position, [0.0, 4.0]);
        assert!(!scrollable.at_end);
    }

    #[test]
    fn stops_at_the_end_and_starts_again_later() {
        let mut scrollable = Scrollable::new();
        let children = [child(0.0, 0.0, 100.0, 1000.0)];
        let size = [100.0, 500.0];
        scrollable.set_auto_scroll(true);
        scrollable.position = [0.0, 501.0];
        scrollable.update(0, size, &children);
        assert_eq!(scrollable.position, [0.0, 500.0]);
        assert!(scrollable.at_end);

        scrollable.update(5999, size, &children);
        assert_eq!(scrollable.position, [0.0, 500.0]);
        assert!(scrollable.at_end);
        scrollable.update(1, size, &children);
        assert_eq!(scrollable.position, [0.0, 0.0]);
        assert!(!scrollable.at_end);
        assert_eq!(scrollable.auto_scroll_accumulator, -5850);
    }

    #[test]
    fn keeps_a_short_content_at_zero() {
        let mut scrollable = Scrollable::new();
        scrollable.update(0, [500.0, 500.0], &[child(0.0, -10.0, 100.0, 100.0)]);
        // The horizontal side is clamped to the right edge, even when it is negative.
        assert_eq!(scrollable.position, [-400.0, 0.0]);
        assert!(scrollable.at_end);
    }

    #[test]
    fn turning_it_off_keeps_where_it_was() {
        let mut scrollable = Scrollable::new();
        scrollable.set_auto_scroll(true);
        scrollable.position = [3.0, 4.0];
        scrollable.at_end = true;
        scrollable.auto_scroll_reset_accumulator = 7;
        scrollable.set_auto_scroll(false);
        assert_eq!(scrollable.position, [3.0, 4.0]);
        assert!(scrollable.at_end);
        assert_eq!(scrollable.direction, [0.0, 0.0]);
        assert_eq!(scrollable.auto_scroll_speed, 0);
        assert_eq!(scrollable.auto_scroll_accumulator, 0);
        assert_eq!(scrollable.auto_scroll_reset_accumulator, 7);
    }

    #[test]
    fn resets_explicitly() {
        let mut scrollable = Scrollable::new();
        let children = [child(0.0, 0.0, 100.0, 2000.0)];
        scrollable.set_auto_scroll(true);
        scrollable.position = [5.0, 200.0];
        scrollable.at_end = true;
        scrollable.auto_scroll_reset_accumulator = 100;
        scrollable.reset();
        assert_eq!(scrollable.position, [0.0, 0.0]);
        assert!(!scrollable.at_end);
        assert_eq!(scrollable.auto_scroll_accumulator, -5850);
        scrollable.update(16, [100.0, 500.0], &children);
        assert_eq!(scrollable.position, [0.0, 0.0]);
    }
}
