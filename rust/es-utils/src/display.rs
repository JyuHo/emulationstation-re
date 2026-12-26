//! The size of the window and of the screen of ES in it, from what the user chose and from the monitors.

use crate::geometry::{Rect, Screen, Transform};
use std::f64::consts::FRAC_PI_2;

/// What the user chose, 0 for the others.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct Chosen {
    pub window_width: i32,
    pub window_height: i32,
    pub width: i32,
    pub height: i32,
    pub offset_x: i32,
    pub offset_y: i32,
    /// The number of quarters of a turn.
    pub turns: i32,
    pub is_windowed: bool,
}

impl Chosen {
    /// The window then takes all the place that it can.
    pub fn is_maximized(&self) -> bool {
        self.is_windowed && self.window_width == 0 && self.width == 0
    }

    /// The first size, before the window is there.
    pub fn first_size(&self, desktop: (i32, i32)) -> Screen {
        let or = |chosen: i32, other: i32| if chosen == 0 { other } else { chosen };
        let window_width = or(self.window_width, desktop.0);
        let window_height = or(self.window_height, desktop.1);
        let mut screen = Screen {
            window_width,
            window_height,
            width: or(self.width, window_width),
            height: or(self.height, window_height),
            offset_x: self.offset_x,
            offset_y: self.offset_y,
            margin_x: 0,
            margin_y: 0,
            turns: self.turns,
        };
        screen.turn_size();
        screen
    }

    /// Goes to a monitor. Returns the place of the window.
    pub fn go_to(&self, monitor: Rect, screen: &mut Screen) -> (i32, i32) {
        if !self.is_windowed {
            screen.fill(monitor.width, monitor.height);
        } else if !self.is_maximized() {
            // In the middle
            return (
                monitor.x + (monitor.width - screen.window_width) / 2,
                monitor.y + (monitor.height - screen.window_height) / 2,
            );
        }
        (monitor.x, monitor.y)
    }

    /// The size that a window on the whole monitor really has.
    pub fn real_size(&self, width: i32, height: i32, screen: &mut Screen) {
        if self.width == 0 && self.height == 0 {
            screen.fill(width, height);
        } else {
            (screen.window_width, screen.window_height) = (width, height);
        }
    }
}

impl Screen {
    fn is_on_its_side(&self) -> bool {
        matches!(self.turns, 1 | 3)
    }

    fn turn_size(&mut self) {
        if self.is_on_its_side() {
            std::mem::swap(&mut self.width, &mut self.height);
        }
    }

    /// The window has this size, and the screen takes all of it.
    fn fill(&mut self, width: i32, height: i32) {
        (self.window_width, self.window_height) = (width, height);
        (self.width, self.height) = (width, height);
        self.turn_size();
    }

    /// The place of the screen in the window. Its margins are only for a screen that is not turned.
    pub fn viewport(&self) -> Rect {
        match self.turns {
            0 => self.viewport_with_margins(),
            1..=3 => self.in_window(Rect::new(0, 0, self.width, self.height)),
            _ => Rect::default(),
        }
    }

    pub fn viewport_with_margins(&self) -> Rect {
        Rect::new(
            self.offset_x + self.margin_x,
            self.offset_y + self.margin_y,
            self.width - 2 * self.margin_x,
            self.height - 2 * self.margin_y,
        )
    }

    /// From the places on the screen to the ones of the graphics card.
    pub fn projection(&self) -> Transform {
        let mut projection = Transform::IDENTITY;
        let (width, height) = (self.width as f32, self.height as f32);
        let (seen, back) = match self.turns {
            0 => ((width, height), None),
            1 => ((height, width), Some([0.0, -height, 0.0])),
            2 => ((width, height), Some([-width, -height, 0.0])),
            3 => ((height, width), Some([-width, 0.0, 0.0])),
            _ => return projection,
        };
        projection.project((0.0, seen.0), (seen.1, 0.0), (-1.0, 1.0));
        if let Some(back) = back {
            let angle = f64::from(self.turns) * FRAC_PI_2;
            projection.rotate(angle as f32, [0.0, 0.0, 1.0]);
            projection.translate(back);
        }
        projection
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn size(screen: &Screen) -> [i32; 4] {
        let Screen {
            window_width,
            window_height,
            width,
            height,
            ..
        } = *screen;
        [window_width, window_height, width, height]
    }

    #[test]
    fn sizes() {
        let mut chosen = Chosen::default();
        assert_eq!(
            size(&chosen.first_size((1920, 1080))),
            [1920, 1080, 1920, 1080]
        );
        chosen.turns = 1;
        let mut screen = chosen.first_size((1920, 1080));
        assert_eq!(size(&screen), [1920, 1080, 1080, 1920]);
        assert_eq!(
            chosen.go_to(Rect::new(1920, 0, 800, 600), &mut screen),
            (1920, 0)
        );
        assert_eq!(size(&screen), [800, 600, 600, 800]);
        chosen.width = 320;
        chosen.real_size(1000, 700, &mut screen);
        assert_eq!(size(&screen), [1000, 700, 600, 800]);
    }

    #[test]
    fn windows() {
        let mut chosen = Chosen {
            is_windowed: true,
            ..Chosen::default()
        };
        assert!(chosen.is_maximized());
        chosen.window_width = 1000;
        chosen.window_height = 500;
        assert!(!chosen.is_maximized());
        let mut screen = chosen.first_size((1920, 1080));
        assert_eq!(
            chosen.go_to(Rect::new(100, 0, 1920, 1080), &mut screen),
            (560, 290)
        );
        assert_eq!(size(&screen), [1000, 500, 1000, 500]);
    }

    #[test]
    fn corners_of_the_screen() {
        for turns in 0..4 {
            let chosen = Chosen {
                turns,
                ..Chosen::default()
            };
            let screen = chosen.first_size((1920, 1080));
            assert_eq!(screen.viewport(), Rect::new(0, 0, 1920, 1080));
            let [x, y, _] = screen.projection().apply([0.0, 0.0, 0.0]);
            let corner = [(-1.0, 1.0), (1.0, 1.0), (1.0, -1.0), (-1.0, -1.0)][turns as usize];
            assert!(
                (x - corner.0).abs() < 1e-5 && (y - corner.1).abs() < 1e-5,
                "{turns}: {x} {y}"
            );
        }
    }
}
