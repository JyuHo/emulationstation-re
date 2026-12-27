//! The brightness of the lights of the handheld consoles.

use crate::led::{self, Color};
use crate::path;

fn has(path: &[u8], part: &str) -> bool {
    path.windows(part.len()).any(|at| at == part.as_bytes())
}

/// Whether a light of `/sys/class/leds` tells the brightness of all of them. `has_ring`: the console has `rgb:l1`.
pub fn is_main(light: &[u8], has_ring: bool) -> bool {
    let names = [
        "multicolor",
        ":rgb:joystick_rings",
        "rgb:l1",
        "left_joystick",
        "rgb:kbd_backlight",
        "joystick-left",
    ];
    names.iter().any(|name| has(light, name)) || !has_ring && has(light, "l:r1")
}

/// Rounds to the nearest number.
fn round(value: f32) -> i32 {
    (value + 0.5) as i32
}

/// `value` goes from 0 to `most`. Nothing if the light does not tell how far it goes.
pub fn percent(value: i32, most: i32) -> Option<i32> {
    (most > 0).then(|| round(value as f32 / most as f32 * 100.0).max(0))
}

/// What to write for a light that goes from 0 to `most`.
pub fn value(percent: i32, most: i32) -> i32 {
    round(percent as f32 / 100.0 * most as f32)
}

/// The color to write for the lights that have no brightness of their own.
pub fn dimmed(color: Color, percent: i32) -> Color {
    let part = percent.clamp(0, 100) as f32 / 100.0;
    color.map(|value| round(value as f32 * part))
}

/// The color of the settings, as `255 0 165` or `FF00A5`. White if there is none.
pub fn color(text: &[u8]) -> Color {
    let hexadecimal = || {
        let is_color = text.len() == 6 && text.iter().all(u8::is_ascii_hexdigit);
        let digits = std::str::from_utf8(text).ok().filter(|_| is_color)?;
        let value = i32::from_str_radix(digits, 16).ok()?;
        Some([value >> 16, (value >> 8) & 0xFF, value & 0xFF])
    };
    led::read(text).or_else(hexadecimal).unwrap_or([255; 3])
}

/// Which color a light shows, for those that have one file for each: 0 for red, 1 for green, 2 for blue.
pub fn channel(light: &[u8]) -> Option<usize> {
    let name = path::file_name(light);
    let color = name
        .strip_prefix(b"l:")
        .or(name.strip_prefix(b"r:"))?
        .first()?;
    b"rgb".iter().position(|channel| channel == color)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn brightness() {
        assert_eq!(
            (percent(128, 255), percent(255, 255), percent(5, 0)),
            (Some(50), Some(100), None)
        );
        assert_eq!(
            (value(50, 255), value(100, 255), value(1, 3)),
            (128, 255, 0)
        );
        assert_eq!(dimmed([255, 100, 1], 50), [128, 50, 1]);
        assert_eq!(dimmed([255, 100, 1], 150), [255, 100, 1]);
    }

    #[test]
    fn colors() {
        assert_eq!(
            (color(b"255 0 165"), color(b"FF00a5")),
            ([255, 0, 165], [255, 0, 165])
        );
        for wrong in ["", "255 0", "zzzzzz", "+12345", "-12345", "FF00A"] {
            assert_eq!(color(wrong.as_bytes()), [255; 3], "{wrong}");
        }
    }

    #[test]
    fn lights() {
        assert!(is_main(b"/sys/class/leds/go:rgb:joystick_rings", false));
        assert_eq!(
            (
                is_main(b"/sys/class/leds/l:r1", false),
                is_main(b"/sys/class/leds/l:r1", true)
            ),
            (true, false)
        );
        assert!(!is_main(b"/sys/class/leds/input3::capslock", false));
        let channel = |name: &str| channel(format!("/sys/class/leds/{name}").as_bytes());
        assert_eq!(
            [channel("l:r1"), channel("r:g4"), channel("l:b2")],
            [Some(0), Some(1), Some(2)]
        );
        assert_eq!(
            [channel("l:w1"), channel("rgb:l1"), channel("l:")],
            [None; 3]
        );
    }
}
