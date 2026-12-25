//! The colored lights of the handheld consoles.

use crate::text::trim;

/// Red, green and blue, from 0 to 255
pub type Color = [i32; 3];

/// What a light of `/sys/class/leds` is, from its path
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Light {
    Other,
    RgVitaPro,
    CubeXx,
    LegionGoS,
    LegionGo,
    /// It has a file with its three colors.
    Color,
    /// It is only on or off.
    Monochrome,
    /// Each color of each light has its own file.
    Addressable,
}

pub fn light(path: &[u8]) -> Light {
    let has = |part: &str| path.windows(part.len()).any(|at| at == part.as_bytes());
    // The first that is right: the last ones are more general
    let known = [
        ("joystick-left", Light::RgVitaPro),
        ("rgb:kbd_backlight", Light::CubeXx),
        ("go_s:rgb:joystick_rings", Light::LegionGoS),
        ("go:rgb:joystick_rings", Light::LegionGo),
        ("multicolor", Light::Color),
        (":rgb:joystick_rings", Light::Color),
        ("rgb:l1", Light::Color),
        ("left_joystick", Light::Monochrome),
        ("l:b1", Light::Addressable),
    ];
    let found = known.iter().find(|(part, _)| has(part));
    found.map_or(Light::Other, |(_, light)| *light)
}

fn number(word: &[u8]) -> Option<i32> {
    std::str::from_utf8(word).ok()?.parse().ok()
}

/// The color of a text like `255 0 165`. Nothing if it is not one.
pub fn read(text: &[u8]) -> Option<Color> {
    let mut words = trim(text)
        .split(u8::is_ascii_whitespace)
        .filter(|word| !word.is_empty());
    let mut next = || number(words.next()?);
    Some([next()?, next()?, next()?])
}

/// The text for a light, that has its colors in the order of `channels`: `blue green red` on the Retroid Pocket 5
pub fn write(color: Color, channels: &[u8]) -> String {
    let [red, green, blue] = color.map(|value| value.clamp(0, 255));
    let value = |channel: &[u8]| match channel {
        b"red" => red,
        b"green" => green,
        b"blue" => blue,
        _ => 0,
    };
    let channels = trim(channels).split(|byte| *byte == b' ');
    let values: Vec<_> = channels
        .filter(|channel| !channel.is_empty())
        .map(|channel| value(channel).to_string())
        .collect();
    if values.is_empty() {
        return format!("{red} {green} {blue}");
    }
    values.join(" ")
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn known_lights() {
        let light = |name: &str| super::light(format!("/sys/class/leds/{name}").as_bytes());
        assert_eq!(light("joystick-left"), Light::RgVitaPro);
        assert_eq!(light("rgb:kbd_backlight"), Light::CubeXx);
        assert_eq!(light("go_s:rgb:joystick_rings"), Light::LegionGoS);
        assert_eq!(light("go:rgb:joystick_rings"), Light::LegionGo);
        assert_eq!(light("ayaneo:rgb:joystick_rings"), Light::Color);
        assert_eq!(light("rgb:l1"), Light::Color);
        assert_eq!(light("left_joystick"), Light::Monochrome);
        assert_eq!(light("l:b1"), Light::Addressable);
        assert_eq!(light("input3::capslock"), Light::Other);
    }

    #[test]
    fn colors() {
        assert_eq!(read(b"255 0 165\n"), Some([255, 0, 165]));
        assert_eq!(read(b" 1  2 3 4"), Some([1, 2, 3]));
        for wrong in ["", "255 0", "red", "255,0,165", "1 2 99999999999"] {
            assert_eq!(read(wrong.as_bytes()), None, "{wrong}");
        }
    }

    #[test]
    fn order_of_the_colors() {
        assert_eq!(write([1, 2, 3], b""), "1 2 3");
        assert_eq!(write([1, 2, 300], b"blue green red\n"), "255 2 1");
        assert_eq!(write([-1, 2, 3], b"white  red green"), "0 0 2");
    }
}
