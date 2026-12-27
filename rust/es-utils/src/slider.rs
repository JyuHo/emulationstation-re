//! The sliders and the switches of the menus.

use std::io::Write;

/// A value between two others. Before the smallest one, it can be left to the emulator.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Slider {
    pub min: f32,
    pub max: f32,
    pub step: f32,
    pub value: f32,
    pub has_auto: bool,
}

/// The digits after the point that a step needs.
fn decimals(step: f32) -> usize {
    if step >= 1.0 {
        return 0;
    }
    let text = format!("{step:.6}");
    let digits = text.split_once('.').map_or("", |(_, digits)| digits);
    digits.trim_end_matches('0').len()
}

impl Slider {
    fn auto(&self) -> f32 {
        self.min - self.step
    }

    pub fn is_auto(&self) -> bool {
        self.has_auto && self.value == self.auto()
    }

    /// Takes the nearest value there is. False if it is the same one.
    pub fn set(&mut self, value: f32) -> bool {
        if self.value == value {
            return false;
        }
        self.value = if self.has_auto && value == self.auto() || value.is_nan() {
            value
        } else if value < self.min {
            self.min
        } else if value > self.max {
            self.max
        } else {
            value
        };
        true
    }

    /// The value once it goes a step to the left or to the right.
    pub fn moved(&self, is_right: bool) -> f32 {
        match (self.is_auto(), is_right) {
            (true, false) => self.value,
            (true, true) => self.min,
            (false, false) if self.has_auto && self.value <= self.min => self.auto(),
            (false, false) => self.value - self.step,
            (false, true) => self.value + self.step,
        }
    }

    /// The same when the button is kept: it stops at the ends, and does not go to the automatic value.
    pub fn repeated(&self, is_right: bool) -> f32 {
        if self.is_auto() && !is_right {
            return self.value;
        }
        let step = if is_right { self.step } else { -self.step };
        let next = self.value + step;
        if next < self.min {
            self.min
        } else if next > self.max {
            self.max
        } else {
            next
        }
    }

    /// The value at a place of a line of this length, from its left.
    pub fn at(&self, place: i32, length: f32) -> f32 {
        let place = if place < 0 {
            0
        } else if place as f32 >= length {
            length as i32
        } else {
            place
        };
        if place == 0 && self.has_auto {
            self.auto()
        } else {
            self.min + place as f32 / length * (self.max - self.min)
        }
    }

    /// How far the value is on a line of this length.
    pub fn place(&self, length: f32) -> f32 {
        (self.value - self.min) / (self.max - self.min) * length
    }

    /// `value` as it is shown.
    pub fn text(&self, value: f32, suffix: &[u8]) -> Vec<u8> {
        let mut out = Vec::new();
        // Nothing fails when it writes in memory
        let _ = write!(out, "{value:.*}", decimals(self.step));
        out.extend(suffix);
        out
    }
}

/// The buttons that change a switch.
#[derive(Clone, Copy, PartialEq)]
#[repr(u8)]
pub enum Press {
    Ok,
    Left,
    Right,
}

/// A choice between yes, no, and sometimes what the emulator wants.
#[derive(Clone, Copy, Debug, PartialEq)]
#[repr(C)]
pub struct Switch {
    pub is_on: bool,
    pub has_auto: bool,
    pub is_auto: bool,
}

impl Switch {
    /// From left to right, it goes from no to the automatic choice and to yes. False if it is already at the end.
    pub fn press(&mut self, press: Press) -> bool {
        let is_auto = self.has_auto && self.is_auto;
        let to = press == Press::Right;
        match press {
            Press::Ok if is_auto => (self.is_auto, self.is_on) = (false, true),
            Press::Ok if self.has_auto && !self.is_on => self.is_auto = true,
            Press::Ok => self.is_on = !self.is_on,
            _ if self.is_on == to && !is_auto => return false,
            _ if self.has_auto && !self.is_auto => self.is_auto = true,
            _ => (self.is_auto, self.is_on) = (false, to),
        }
        true
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const VOLUME: Slider = Slider {
        min: 0.0,
        max: 100.0,
        step: 1.0,
        value: 50.0,
        has_auto: false,
    };
    const SHIFT: Slider = Slider {
        min: -20.0,
        max: 20.0,
        step: 0.5,
        value: -20.0,
        has_auto: true,
    };

    #[test]
    fn values() {
        let mut volume = VOLUME;
        assert!(volume.set(200.0) && volume.value == 100.0 && !volume.set(100.0));
        assert!(volume.set(-1.0) && volume.value == 0.0);
        assert_eq!((VOLUME.moved(false), VOLUME.moved(true)), (49.0, 51.0));
        assert_eq!(
            (
                VOLUME.at(-5, 200.0),
                VOLUME.at(50, 200.0),
                VOLUME.at(900, 200.0)
            ),
            (0.0, 25.0, 100.0)
        );
        assert_eq!(VOLUME.place(200.0), 100.0);
    }

    #[test]
    fn automatic_value() {
        let mut shift = SHIFT;
        assert!(shift.set(shift.moved(false)) && shift.is_auto());
        assert_eq!((shift.moved(false), shift.repeated(false)), (-20.5, -20.5));
        assert_eq!((shift.moved(true), shift.repeated(true)), (-20.0, -20.0));
        assert_eq!(
            (
                SHIFT.repeated(false),
                SHIFT.at(0, 100.0),
                SHIFT.at(100, 100.0)
            ),
            (-20.0, -20.5, 20.0)
        );
    }

    #[test]
    fn texts() {
        assert_eq!(VOLUME.text(50.4, b"%"), b"50%");
        assert_eq!(SHIFT.text(-3.0, b""), b"-3.0");
        assert_eq!([1.0, 10.0, 0.1, 0.25, 0.0].map(decimals), [0, 0, 1, 2, 0]);
    }

    #[test]
    fn switches() {
        let mut switch = Switch {
            is_on: true,
            has_auto: true,
            is_auto: false,
        };
        let mut press = |press| (switch.press(press), switch.is_auto, switch.is_on);
        assert_eq!(press(Press::Right), (false, false, true));
        assert_eq!(press(Press::Left), (true, true, true));
        assert_eq!(press(Press::Left), (true, false, false));
        assert_eq!(press(Press::Left), (false, false, false));
        assert_eq!(press(Press::Ok), (true, true, false));
        assert_eq!(press(Press::Ok), (true, false, true));
        assert_eq!(press(Press::Ok), (true, false, false));
    }
}
