//! The numbers of the buttons and axes of a pad: SDL, that ES uses, and the `udev` driver of `RetroArch` do not count
//! them in the same order. Both orders come from the codes that Linux gives.

use std::ops::Range;

// linux/input-event-codes.h
const KEY_UP: i32 = 103;
const KEY_DOWN: i32 = 108;
const BTN_MISC: i32 = 0x100;
const BTN_JOYSTICK: i32 = 0x120;
const KEY_MAX: i32 = 0x2FF;
const ABS_HATS: Range<i32> = 0x10..0x18;
const ABS_MISC: i32 = 0x28;
const ABS_MAX: i32 = 0x3F;

/// `RetroArch` ignores the next ones
const UDEV_BUTTONS: usize = 64;
const UDEV_AXES: usize = 32;

/// An axis of a pad, as Linux describes it
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Axis {
    pub code: i32,
    pub minimum: i32,
    pub maximum: i32,
    pub fuzz: i32,
    pub flat: i32,
    pub resolution: i32,
}

/// The code of each button and axis, in the order of its numbers
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Layout {
    pub sdl_buttons: Vec<i32>,
    pub udev_buttons: Vec<i32>,
    pub sdl_axes: Vec<i32>,
    pub udev_axes: Vec<i32>,
    /// The hats of the pad, among the four of Linux
    pub sdl_hats: Vec<i32>,
}

/// Whether SDL makes a hat of two axes, as its `GuessIfAxesAreDigitalHat`
fn is_hat(pair: [Option<&Axis>; 2], are_all_digital: bool) -> bool {
    let is_there = pair.iter().any(Option::is_some);
    let mut axes = pair.iter().flatten();
    let is_small = axes
        .clone()
        .all(|axis| (axis.minimum, axis.maximum) == (-1, 1));
    let is_raw = axes.all(|axis| (axis.fuzz, axis.flat, axis.resolution) == (0, 0, 0));
    is_there && (are_all_digital || is_small || is_raw)
}

impl Layout {
    /// The layout of a pad that has these buttons and axes
    pub fn new(keys: &[i32], axes: &[Axis], are_hats_digital: bool) -> Self {
        let mut keys = keys.to_vec();
        keys.sort_unstable();
        let range = |range: Range<i32>| keys.iter().copied().filter(move |key| range.contains(key));

        let hat = |number: i32| {
            let code = ABS_HATS.start + number * 2;
            let find = |code| axes.iter().find(|axis| axis.code == code);
            is_hat([find(code), find(code + 1)], are_hats_digital)
        };
        let sdl_hats: Vec<i32> = (0..4).filter(|&number| hat(number)).collect();

        let mut axes = axes.to_vec();
        axes.sort_by_key(|axis| axis.code);
        let is_in_hat = |code: i32| {
            ABS_HATS.contains(&code) && sdl_hats.contains(&((code - ABS_HATS.start) / 2))
        };
        let sdl_axes = axes.iter().map(|axis| axis.code);
        let sdl_axes = sdl_axes.filter(|&code| (0..ABS_MAX).contains(&code) && !is_in_hat(code));
        let udev_axes = axes.iter().filter(|axis| {
            (0..ABS_MISC).contains(&axis.code)
                && !ABS_HATS.contains(&axis.code)
                && axis.maximum > axis.minimum
        });

        let mut udev_buttons: Vec<i32> = range(KEY_UP..KEY_DOWN + 1)
            .chain(range(BTN_MISC..KEY_MAX))
            .chain(range(0..KEY_UP))
            .chain(range(KEY_DOWN + 1..BTN_MISC))
            .collect();
        udev_buttons.dedup();
        udev_buttons.truncate(UDEV_BUTTONS);
        Layout {
            sdl_buttons: range(BTN_JOYSTICK..KEY_MAX)
                .chain(range(0..BTN_JOYSTICK))
                .collect(),
            udev_buttons,
            sdl_axes: sdl_axes.collect(),
            udev_axes: udev_axes.map(|axis| axis.code).take(UDEV_AXES).collect(),
            sdl_hats,
        }
    }
}

/// The number, in the second order, of what has this number in the first one
pub fn convert(number: i32, from: &[i32], to: &[i32]) -> Option<i32> {
    let code = from.get(usize::try_from(number).ok()?)?;
    let position = to.iter().position(|other| other == code)?;
    i32::try_from(position).ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn two_orders() {
        let axis = |code, minimum, maximum| Axis {
            code,
            minimum,
            maximum,
            flat: 1,
            ..Axis::default()
        };
        let axes = [
            axis(0x13, -1, 1),
            axis(0x12, -1, 1),
            axis(1, 0, 255),
            axis(0, 0, 0),
            axis(0x10, 0, 9),
        ];
        let layout = Layout::new(&[0x130, 0x101, 105, 30, 0x120], &axes, false);
        assert_eq!(layout.sdl_buttons, [0x120, 0x130, 30, 105, 0x101]);
        assert_eq!(layout.udev_buttons, [105, 0x101, 0x120, 0x130, 30]);
        assert_eq!(layout.sdl_axes, [0, 1, 0x10]);
        assert_eq!(layout.udev_axes, [1]);
        assert_eq!(layout.sdl_hats, [1]);
        assert_eq!(Layout::new(&[], &axes, true).sdl_hats, [0, 1]);
        assert_eq!(
            convert(1, &layout.sdl_buttons, &layout.udev_buttons),
            Some(3)
        );
        assert_eq!(convert(-1, &layout.sdl_axes, &layout.udev_axes), None);
    }
}
