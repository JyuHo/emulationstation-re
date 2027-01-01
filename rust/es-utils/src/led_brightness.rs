//! The brightness of the lights of the handheld consoles.

use crate::led::{self, Color};
use crate::numbers::to_integer;
use crate::path;

fn has(path: &[u8], part: &str) -> bool {
    path.windows(part.len()).any(|at| at == part.as_bytes())
}

/// The brightness kept in the settings: 100 when it is empty.
pub fn setting_percent(setting: &[u8]) -> i32 {
    if setting.is_empty() {
        100
    } else {
        to_integer(setting)
    }
}

/// Keeps a brightness between 0 and 100.
pub fn clamp_percent(percent: i32) -> i32 {
    percent.clamp(0, 100)
}

/// The paths of `brightness` and `max_brightness` in a light folder.
pub fn brightness_paths(directory: &[u8]) -> (Vec<u8>, Vec<u8>) {
    (
        [directory, &b"/brightness"[..]].concat(),
        [directory, &b"/max_brightness"[..]].concat(),
    )
}

/// The light that gives the brightness of all of them, with its paths.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct MainBrightness {
    pub directory: Vec<u8>,
    pub brightness: Vec<u8>,
    pub maximum: Vec<u8>,
}

/// Finds the first light that gives the brightness of all of them, as the old loop of `getLEDBrightness` did.
pub fn main_brightness(
    directories: &[&[u8]],
    has_ring: bool,
    exists: impl Fn(&[u8]) -> bool,
) -> Option<MainBrightness> {
    for directory in directories {
        if !is_main(directory, has_ring) {
            continue;
        }
        let (brightness, maximum) = brightness_paths(directory);
        if exists(&brightness) && exists(&maximum) {
            return Some(MainBrightness {
                directory: directory.to_vec(),
                brightness,
                maximum,
            });
        }
    }
    None
}

/// The brightness file of a light when it is one of the `rgb:l`/`rgb:r` pair.
pub fn rgb_brightness_path(light: &[u8]) -> Option<Vec<u8>> {
    (has(light, "/rgb:l") || has(light, "/rgb:r")).then(|| [light, &b"/brightness"[..]].concat())
}

/// The brightness files of the addressable lights, by channel: red, green and blue.
pub fn addressable_files(entries: &[&[u8]]) -> [Vec<Vec<u8>>; 3] {
    let mut files: [Vec<Vec<u8>>; 3] = Default::default();
    for entry in entries {
        for (channel, part) in [":r", ":g", ":b"].iter().enumerate() {
            if has(entry, part) {
                files[channel].push([*entry, &b"/brightness"[..]].concat());
            }
        }
    }
    files
}

/// Where `setLEDBrightness` writes the brightness.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Target {
    None = 0,
    Rg55G1 = 1,
    ConfigColours = 2,
    RgbPairs = 3,
    AddressableChannels = 4,
    File = 5,
}

/// The branch that writes the brightness of a light.
pub fn target(name: &[u8], brightness_path: &[u8]) -> Target {
    let model = led::model(name);
    if led::script_brightness(model) {
        Target::Rg55G1
    } else if led::config_colours_brightness(model) {
        Target::ConfigColours
    } else if has(brightness_path, "rgb:l") {
        Target::RgbPairs
    } else if has(brightness_path, "/l:") || has(brightness_path, "/r:") {
        Target::AddressableChannels
    } else {
        Target::File
    }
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
    fn settings_and_paths() {
        assert_eq!(
            (
                setting_percent(b""),
                setting_percent(b"42"),
                setting_percent(b"abc")
            ),
            (100, 42, 0)
        );
        assert_eq!(
            (clamp_percent(-5), clamp_percent(40), clamp_percent(180)),
            (0, 40, 100)
        );
        assert_eq!(
            brightness_paths(b"/sys/class/leds/x"),
            (
                b"/sys/class/leds/x/brightness".to_vec(),
                b"/sys/class/leds/x/max_brightness".to_vec()
            )
        );
        let existing = |path: &[u8]| {
            path == b"/sys/class/leds/rgb:l1/brightness"
                || path == b"/sys/class/leds/rgb:l1/max_brightness"
        };
        let found = main_brightness(
            &[b"/sys/class/leds/other", b"/sys/class/leds/rgb:l1"],
            false,
            existing,
        )
        .unwrap();
        assert_eq!(found.directory, b"/sys/class/leds/rgb:l1");
        assert_eq!(found.brightness, b"/sys/class/leds/rgb:l1/brightness");
        assert_eq!(found.maximum, b"/sys/class/leds/rgb:l1/max_brightness");
        assert!(main_brightness(&[b"/sys/class/leds/l:r1"], true, |_| true).is_none());

        assert_eq!(
            rgb_brightness_path(b"/sys/class/leds/rgb:l1"),
            Some(b"/sys/class/leds/rgb:l1/brightness".to_vec())
        );
        assert_eq!(
            rgb_brightness_path(b"/sys/class/leds/x/rgb:r2"),
            Some(b"/sys/class/leds/x/rgb:r2/brightness".to_vec())
        );
        assert_eq!(rgb_brightness_path(b"/sys/class/leds/l:r1"), None);

        let files = addressable_files(&[
            b"/sys/class/leds/l:r1",
            b"/sys/class/leds/l:g1",
            b"/sys/class/leds/l:b1",
            b"/sys/class/leds/r:r2",
        ]);
        assert_eq!(
            files,
            [
                vec![
                    b"/sys/class/leds/l:r1/brightness".to_vec(),
                    b"/sys/class/leds/r:r2/brightness".to_vec()
                ],
                vec![b"/sys/class/leds/l:g1/brightness".to_vec()],
                vec![b"/sys/class/leds/l:b1/brightness".to_vec()],
            ]
        );

        assert_eq!(target(b"rg55g1", b"/l:r1"), Target::Rg55G1);
        assert_eq!(target(b"cubexx", b"/l:r1"), Target::ConfigColours);
        assert_eq!(target(b"other", b"/sys/rgb:l1"), Target::RgbPairs);
        assert_eq!(target(b"other", b"/sys/l:r1"), Target::AddressableChannels);
        assert_eq!(target(b"other", b"/sys/led/brightness"), Target::File);
        assert_eq!(target(b"monochrome", b"/l:r1"), Target::AddressableChannels);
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
