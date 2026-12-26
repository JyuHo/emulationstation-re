//! The configuration of the pads: which one of `es_input.cfg` is for a pad, the names of the buttons, and how long
//! they are held.

use crate::case::lower;

/// The names of `InputType` in the files, in the order of its numbers.
const KINDS: [&str; 5] = ["axis", "button", "hat", "key", "cec-button"];

/// The name of a kind of input in the files.
pub fn kind_name(kind: i32) -> &'static str {
    let place = usize::try_from(kind).ok();
    place
        .and_then(|place| KINDS.get(place))
        .copied()
        .unwrap_or("error")
}

/// The number of a kind of input. The one after the last is for a name that is not known.
pub fn kind_number(name: &[u8]) -> usize {
    let place = KINDS.iter().position(|kind| kind.as_bytes() == name);
    place.unwrap_or(KINDS.len())
}

/// A configuration of `es_input.cfg`.
#[derive(Clone, Copy, Debug)]
pub struct Config<'a> {
    /// `joystick`, or `keyboard`...
    pub kind: &'a [u8],
    pub guid: &'a [u8],
    pub name: &'a [u8],
}

/// How to look for the configuration of a pad.
#[derive(Clone, Copy, Debug)]
#[repr(u8)]
pub enum Search {
    Exact,
    Approximate,
    Batocera,
}

impl Search {
    /// The place of the first configuration for this pad.
    pub fn find(self, configs: &[Config], guid: &[u8], name: &[u8]) -> Option<usize> {
        match self {
            Self::Exact => find(configs, guid, name),
            Self::Approximate => find_approximate(configs, guid, name),
            Self::Batocera => find_batocera(configs, guid, name),
        }
    }
}

/// The place of the CRC-16 of the name, that SDL puts in the GUID since its version 2.26.
const CRC: std::ops::Range<usize> = 4..8;

/// The configuration of this pad: the same name and GUID, or the same GUID without its CRC.
fn find(configs: &[Config], guid: &[u8], name: &[u8]) -> Option<usize> {
    let mut old_guid = guid.to_vec();
    for digit in old_guid.iter_mut().take(CRC.end).skip(CRC.start) {
        *digit = b'0';
    }
    let first = |guid: &[u8]| {
        configs
            .iter()
            .position(|config| (config.guid, config.name) == (guid, name))
    };
    first(guid).or_else(|| first(&old_guid))
}

/// One with the same GUID, or else with the same name.
fn find_approximate(configs: &[Config], guid: &[u8], name: &[u8]) -> Option<usize> {
    let same_guid = configs.iter().position(|config| config.guid == guid);
    same_guid.or_else(|| configs.iter().position(|config| config.name == name))
}

fn without_crc(guid: &[u8]) -> Vec<u8> {
    let mut guid = lower(guid);
    if guid.len() == 32 {
        guid[CRC].fill(b'0');
    }
    guid
}

/// The one of Batocera for this pad: the same GUID and name if possible, or else the same GUID.
fn find_batocera(configs: &[Config], guid: &[u8], name: &[u8]) -> Option<usize> {
    let guid = without_crc(guid);
    let is_pad = |config: &Config| config.kind == b"joystick" && without_crc(config.guid) == guid;
    let same_name = configs
        .iter()
        .position(|config| config.name == name && is_pad(config));
    same_name.or_else(|| configs.iter().position(is_pad))
}

/// The direction of the left stick that does the same as a direction of the pad, and whether it is the other way of the
/// one that is configured.
pub fn stick(direction: &[u8]) -> Option<(&'static str, bool)> {
    match direction {
        b"left" => Some(("joystick1left", false)),
        b"right" => Some(("joystick1left", true)),
        b"up" => Some(("joystick1up", false)),
        b"down" => Some(("joystick1up", true)),
        _ => None,
    }
}

/// What to write or to draw for a button.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(u8)]
pub enum Sign {
    /// Its letter in the help
    Label,
    /// Its place on the pad
    Place,
    Picture,
}

/// What a button is called. `is_a_south`: whether A is the button at the bottom of the pad, and B the one on the right.
/// None if it is its own name.
pub fn button_sign(button: &[u8], sign: Sign, is_a_south: bool) -> Option<&'static str> {
    let is_south = match button {
        b"a" => is_a_south,
        b"b" => !is_a_south,
        b"x" if sign == Sign::Picture => return Some(":/help/buttons_north.svg"),
        b"y" if sign == Sign::Picture => return Some(":/help/buttons_west.svg"),
        _ => return None,
    };
    // The letters of the help are those of a pad where A is on the right
    Some(match (sign, is_south) {
        (Sign::Label, true) => "b",
        (Sign::Label, false) => "a",
        (Sign::Place, true) => "SOUTH",
        (Sign::Place, false) => "EAST",
        (Sign::Picture, true) => ":/help/buttons_south.svg",
        (Sign::Picture, false) => ":/help/buttons_east.svg",
    })
}

/// A button is held after this time, in milliseconds.
const HOLD_TIME: i32 = 500;

/// A button that does one thing when it is pressed, and another one when it is held.
#[derive(Clone, Copy, Debug, Default)]
#[repr(C)]
pub struct HeldButton {
    time: i32,
    is_pressed: bool,
}

impl HeldButton {
    /// An input was used: this button (whether it is down) or another one. Returns whether the button was pressed and
    /// released before it was held.
    pub fn input(&mut self, button: Option<bool>) -> bool {
        let is_pressed = button.unwrap_or(false);
        let was_pressed = std::mem::replace(&mut self.is_pressed, is_pressed);
        if is_pressed && !was_pressed {
            self.time = 0;
        }
        button == Some(false) && was_pressed
    }

    /// Returns whether the button is now held. It is told once.
    pub fn wait(&mut self, time: i32) -> bool {
        if !self.is_pressed {
            return false;
        }
        self.time = self.time.saturating_add(time);
        self.is_pressed = self.time < HOLD_TIME;
        !self.is_pressed
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::inputs::Kind;

    #[test]
    fn kinds() {
        assert_eq!(kind_name(Kind::Hat as i32), "hat");
        assert_eq!((kind_name(-1), kind_name(5)), ("error", "error"));
        assert_eq!((kind_number(b"cec-button"), kind_number(b"Axis")), (4, 5));
    }

    fn config<'a>(kind: &'a str, guid: &'a str, name: &'a str) -> Config<'a> {
        Config {
            kind: kind.as_bytes(),
            guid: guid.as_bytes(),
            name: name.as_bytes(),
        }
    }

    #[test]
    fn configs() {
        let (new, old) = (
            "0300ABCD5e0400008e02000014010000",
            "030000005e0400008e02000014010000",
        );
        let configs = [
            config("keyboard", old, "Pad"),
            config("joystick", old, "Other"),
            config("joystick", old, "Pad"),
            config("joystick", new, "Third"),
        ];
        assert_eq!(find(&configs, new.as_bytes(), b"Third"), Some(3));
        assert_eq!(find(&configs, new.as_bytes(), b"Pad"), Some(0));
        assert_eq!(find(&configs, new.as_bytes(), b"Other"), Some(1));
        assert_eq!(find(&configs, new.as_bytes(), b"None"), None);
        assert_eq!(find_approximate(&configs, new.as_bytes(), b"Pad"), Some(3));
        assert_eq!(find_approximate(&configs, b"1", b"Pad"), Some(0));
        assert_eq!(find_batocera(&configs, new.as_bytes(), b"Pad"), Some(2));
        assert_eq!(find_batocera(&configs, new.as_bytes(), b"None"), Some(1));
        assert_eq!(find(&configs, b"03", b"Pad"), None);
    }

    #[test]
    fn signs() {
        let signs = |button: &str, is_a_south| {
            [Sign::Label, Sign::Place, Sign::Picture]
                .map(|sign| button_sign(button.as_bytes(), sign, is_a_south))
        };
        let south = [Some("b"), Some("SOUTH"), Some(":/help/buttons_south.svg")];
        assert_eq!((signs("a", true), signs("b", false)), (south, south));
        assert_eq!(signs("a", false)[1], Some("EAST"));
        assert_eq!(signs("x", true)[..2], [None, None]);
        assert_eq!(signs("start", true), [None; 3]);
    }

    #[test]
    fn presses() {
        let mut button = HeldButton::default();
        assert!(!button.input(Some(false)) && !button.input(Some(true)));
        assert!(!button.wait(499) && button.input(Some(false)));
        // Held: the release does nothing more
        assert!(!button.input(Some(true)) && !button.wait(499) && button.wait(1));
        assert!(!button.wait(1000) && !button.input(Some(false)));
        // Another button
        assert!(!button.input(Some(true)) && !button.input(None) && !button.input(Some(false)));
    }
}
