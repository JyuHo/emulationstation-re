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

/// The two orders of a pad: the codes of its buttons, of its axes and its hats.
#[derive(Clone, Copy)]
pub struct Orders<'a> {
    pub sdl_buttons: &'a [i32],
    pub udev_buttons: &'a [i32],
    pub sdl_axes: &'a [i32],
    pub udev_axes: &'a [i32],
    pub sdl_hats: &'a [i32],
}

/// Translate a binding between the two enumerations by its code. `kind`: 0 for a button, 1 for
/// an axis, 2 for a hat and 3 for a key. Keys stay unchanged; a code that the target order does
/// not have is dropped.
pub fn convert_binding(orders: &Orders, kind: u8, number: i32, to_udev: bool) -> Option<i32> {
    const UDEV_HATS: [i32; 4] = [0, 1, 2, 3];
    match kind {
        0 => {
            let (from, to) = if to_udev {
                (orders.sdl_buttons, orders.udev_buttons)
            } else {
                (orders.udev_buttons, orders.sdl_buttons)
            };
            convert(number, from, to)
        }
        1 => {
            let (from, to) = if to_udev {
                (orders.sdl_axes, orders.udev_axes)
            } else {
                (orders.udev_axes, orders.sdl_axes)
            };
            convert(number, from, to)
        }
        2 => {
            if to_udev {
                convert(number, orders.sdl_hats, &UDEV_HATS)
            } else {
                convert(number, &UDEV_HATS, orders.sdl_hats)
            }
        }
        3 => Some(number),
        _ => None,
    }
}

/// Whether the two enumerations agree on every button and axis, and the hats are already in
/// order from zero.
pub fn same_numbering(orders: &Orders) -> bool {
    orders.sdl_buttons == orders.udev_buttons
        && orders.sdl_axes == orders.udev_axes
        && orders
            .sdl_hats
            .iter()
            .enumerate()
            .all(|(index, hat)| *hat == index as i32)
}

/// Whether SDL treats every hat as digital, from the value of `SDL_JOYSTICK_LINUX_DIGITAL_HATS`.
/// An unset or empty value means digital hats; "0" and "false" do not.
pub fn digital_hats(value: &[u8]) -> bool {
    let value = crate::text::until_zero(value);
    value.is_empty() || (value != b"0" && value != b"false")
}

/// Whether a device path is one under `/dev/input` that the launcher may open.
pub fn valid_device_path(path: &[u8]) -> bool {
    !path.is_empty() && path.starts_with(b"/dev/input/")
}

/// Whether the emulator reads the numbers of udev: RetroArch is the only one.
pub fn uses_udev(emulator: &[u8]) -> bool {
    crate::menu_choices::is_retroarch_emulator(emulator)
}

impl Layout {
    pub fn orders(&self) -> Orders<'_> {
        Orders {
            sdl_buttons: &self.sdl_buttons,
            udev_buttons: &self.udev_buttons,
            sdl_axes: &self.sdl_axes,
            udev_axes: &self.udev_axes,
            sdl_hats: &self.sdl_hats,
        }
    }

    /// The same control in the other numbering.
    pub fn convert_binding(&self, kind: u8, number: i32, to_udev: bool) -> Option<i32> {
        convert_binding(&self.orders(), kind, number, to_udev)
    }

    /// Whether the two enumerations are the same for this pad.
    pub fn same_numbering(&self) -> bool {
        same_numbering(&self.orders())
    }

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

    #[test]
    fn bindings_hats_and_same_numbering() {
        let layout = Layout {
            sdl_buttons: vec![0x120, 0x130, 30],
            udev_buttons: vec![30, 0x120, 0x130],
            sdl_axes: vec![0, 1, 16],
            udev_axes: vec![1],
            sdl_hats: vec![1],
        };
        assert_eq!(layout.convert_binding(0, 2, true), Some(0));
        assert_eq!(layout.convert_binding(0, 0, true), Some(1));
        assert_eq!(layout.convert_binding(0, 3, true), None);
        assert_eq!(layout.convert_binding(1, 1, true), Some(0));
        assert_eq!(layout.convert_binding(1, 2, true), None);
        assert_eq!(layout.convert_binding(2, 0, true), Some(1));
        assert_eq!(layout.convert_binding(2, 1, true), None);
        assert_eq!(layout.convert_binding(2, 0, false), None);
        assert_eq!(layout.convert_binding(2, 1, false), Some(0));
        assert_eq!(layout.convert_binding(3, 97, true), Some(97));
        assert_eq!(layout.convert_binding(3, -4, false), Some(-4));
        assert_eq!(layout.convert_binding(4, 0, true), None);
        assert!(!layout.same_numbering());

        let same = Layout::new(&[0x130], &[], true);
        assert!(same.same_numbering());
        let hats = Layout {
            sdl_hats: vec![0, 2],
            ..same
        };
        assert!(!hats.same_numbering());

        assert!(digital_hats(b""));
        assert!(digital_hats(b"1"));
        assert!(digital_hats(b"true"));
        assert!(!digital_hats(b"0"));
        assert!(!digital_hats(b"false"));
        assert!(digital_hats(b"\0false"));
        assert!(!digital_hats(b"0\0false"));
        assert!(valid_device_path(b"/dev/input/event0"));
        assert!(valid_device_path(b"/dev/input/"));
        assert!(!valid_device_path(b"/dev/input"));
        assert!(!valid_device_path(b"/etc/passwd"));
        assert!(!valid_device_path(b""));
        assert!(uses_udev(b"libretro"));
        assert!(uses_udev(b"retroarch"));
        assert!(!uses_udev(b"dolphin"));
        assert!(!uses_udev(b"RetroArch"));
    }
}
