//! The buttons and axes of the pads in ES: which one was used, what it is for, and which player has which pad.

use crate::numbers::to_integer;
use crate::settings_page::tr;
use crate::text::split;
use crate::ui_texts::{self, Texts, Value};

/// The numbers are those of `InputType` in C++.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Kind {
    Axis = 0,
    Button = 1,
    Hat = 2,
}

/// A button, a direction of an axis or of a hat, or a key.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(C)]
pub struct Input {
    /// A `Kind`, or another number for a key
    pub kind: i32,
    pub id: i32,
    /// The direction. 0 when it is released
    pub value: i32,
}

impl Input {
    /// Whether `used` is this input. The release of an axis or of a hat is the one of all its directions.
    pub fn is(&self, used: &Self) -> bool {
        let is_direction = match self.kind {
            kind if kind == Kind::Hat as i32 => used.value & self.value != 0,
            kind if kind == Kind::Axis as i32 => used.value == self.value,
            _ => true,
        };
        (self.kind, self.id) == (used.kind, used.id) && (used.value == 0 || is_direction)
    }
}

/// The names of the inputs in the mappings of SDL, and in ES. The names of A and B are those of their places.
const NAMES: [(&str, &str); 20] = [
    ("a", "b"),
    ("b", "a"),
    ("x", "y"),
    ("y", "x"),
    ("back", "select"),
    ("start", "start"),
    ("leftshoulder", "pageup"),
    ("rightshoulder", "pagedown"),
    ("dpup", "up"),
    ("dpright", "right"),
    ("dpdown", "down"),
    ("dpleft", "left"),
    ("leftx", "joystick1left"),
    ("lefty", "joystick1up"),
    ("rightx", "joystick2left"),
    ("righty", "joystick2up"),
    ("lefttrigger", "l2"),
    ("righttrigger", "r2"),
    ("leftstick", "l3"),
    ("rightstick", "r3"),
];

/// What the mappings of SDL have, and ES does not use.
const IGNORED: [&str; 16] = [
    "platform", "crc", "hint", "sdk", "guide", "touchpad", "paddle1", "paddle2", "paddle3",
    "paddle4", "misc1", "misc2", "misc3", "misc4", "misc5", "misc6",
];

/// An input in a mapping of SDL: `b1`, `h0.4`, `a2`, `-a2`, or `a2~` for an axis that goes the other way.
fn sdl_input(text: &[u8], is_stick: bool) -> Option<Input> {
    let (is_negative, text) = match text {
        [b'-', rest @ ..] => (true, rest),
        [b'+', rest @ ..] => (false, rest),
        _ => (false, text),
    };
    let (kind, number) = text.split_first()?;
    let (kind, id, value) = match kind {
        b'a' => {
            let (number, is_inverted) = match number {
                [number @ .., b'~'] => (number, true),
                _ => (number, false),
            };
            // ES names the sticks by their directions to the left and up, that are negative
            let is_negative = is_negative ^ is_inverted ^ is_stick;
            (Kind::Axis, number, if is_negative { -1 } else { 1 })
        }
        b'b' => (Kind::Button, number, 1),
        b'h' => {
            let mut parts = Vec::new();
            split(number, b'.', true, |part| parts.push(to_integer(part)));
            let [id, value, ..] = parts[..] else {
                return None;
            };
            return Some(Input {
                kind: Kind::Hat as i32,
                id,
                value,
            });
        }
        _ => return None,
    };
    Some(Input {
        kind: kind as i32,
        id: to_integer(id),
        value,
    })
}

/// Reads a mapping of SDL. `add` receives the name of each input in ES, and `unknown` the names that are not known.
/// `is_a_south`: whether the button A of ES is the one at the bottom, as the one of SDL.
pub fn read_sdl(
    mapping: &[u8],
    is_a_south: bool,
    mut add: impl FnMut(&str, Input),
    mut unknown: impl FnMut(&[u8]),
) {
    split(mapping, b',', true, |item| {
        let Some(colon) = item.iter().position(|byte| *byte == b':') else {
            return;
        };
        let (key, value) = (&item[..colon], &item[colon + 1..]);
        let Some((sdl_name, name)) = NAMES.iter().find(|name| name.0.as_bytes() == key) else {
            if !IGNORED.iter().any(|name| name.as_bytes() == key) {
                unknown(key);
            }
            return;
        };
        let is_a_or_b = matches!(*name, "a" | "b");
        let name = if is_a_south && is_a_or_b {
            sdl_name
        } else {
            name
        };
        if let Some(input) = sdl_input(value, name.starts_with("joystick")) {
            add(name, input);
        }
    });
}

/// An axis below this is at rest.
const DEAD_ZONE: i32 = 23000;

/// The new direction of an axis, if it left its place at rest or came back to it: -1, 0 or 1. `start` is its value at
/// rest, and `previous` its last value without it.
pub fn axis_direction(value: i32, start: i32, previous: &mut i32) -> Option<i32> {
    let value = value - start;
    let is_used = |value: i32| value.abs() > DEAD_ZONE;
    let has_changed = is_used(value) != is_used(*previous);
    *previous = value;
    has_changed.then(|| if is_used(value) { value.signum() } else { 0 })
}

/// A pad that is plugged in.
#[derive(Clone, Copy, Debug)]
pub struct Pad<'a> {
    pub path: &'a [u8],
    pub name: &'a [u8],
    pub guid: &'a [u8],
    /// Its place in the list of SDL
    pub index: i32,
}

/// The pad that the user chose for a player.
#[derive(Clone, Copy, Debug)]
pub struct Choice<'a> {
    pub path: &'a [u8],
    pub name: &'a [u8],
    pub guid: &'a [u8],
}

type Rule = fn(&Pad, &Choice) -> bool;

/// What makes a pad the one that a player chose, the best rule first.
const CHOSEN: [Rule; 3] = [
    |pad, choice| !choice.path.is_empty() && pad.path == choice.path,
    |pad, choice| (pad.name, pad.guid) == (choice.name, choice.guid),
    |pad, choice| pad.name == choice.name,
];

/// The place in `pads` of the one that each player chose, if it is plugged in.
pub fn chosen(pads: &[Pad], choices: &[Choice]) -> Vec<Option<usize>> {
    give(pads, choices, &CHOSEN)
}

/// The place in `pads` of the one of each player: the one they chose, or else one that is free. If there are not enough
/// of them, the last players leave theirs to the first ones.
pub fn assign(pads: &[Pad], choices: &[Choice]) -> Vec<Option<usize>> {
    let [path, model, name] = CHOSEN;
    let mut players = give(pads, choices, &[path, model, name, |_, _| true]);

    for player in 0..players.len() {
        if players[player].is_none() {
            let last = players.iter().rposition(Option::is_some);
            if let Some(last) = last.filter(|&last| last > player) {
                players.swap(player, last);
            }
        }
    }
    players
}

/// Gives a pad to the players, a rule after the other.
fn give(pads: &[Pad], choices: &[Choice], rules: &[Rule]) -> Vec<Option<usize>> {
    let mut free: Vec<usize> = (0..pads.len()).collect();
    free.sort_by_key(|&pad| (pads[pad].path, pads[pad].index));
    let mut players = vec![None; choices.len()];
    for is_wanted in rules {
        for (player, choice) in players.iter_mut().zip(choices) {
            if player.is_none() {
                let place = free.iter().position(|&pad| is_wanted(&pads[pad], choice));
                *player = place.map(|place| free.remove(place));
            }
        }
    }
    players
}

/// The name of the choice that uses no particular pad.
pub const DEFAULT_PAD_NAME: &[u8] = b"DEFAULT";

pub fn pad_label(device_index: i32, name: &[u8]) -> Vec<u8> {
    [format!("#{device_index} ").as_bytes(), name].concat()
}

/// Whether the pad that a player chose is absent: the player has a profile, and it is not the default pad.
pub fn player_missing(place: i32, chosen_name: &[u8]) -> bool {
    place < 0 && !chosen_name.is_empty() && chosen_name != DEFAULT_PAD_NAME
}

/// Whether the default choice of the list of a player is selected.
pub fn player_default_selected(place: i32, is_missing: bool) -> bool {
    place < 0 && !is_missing
}

/// Whether the pad at this place of the list of plugged pads is the one of the player.
pub fn player_pad_selected(place: i32, pad_index: usize) -> bool {
    i32::try_from(pad_index).ok() == Some(place)
}

/// What the page of the controllers does with the pad selected for a player when it closes.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PadSave {
    Unchanged,
    Default,
    Pad(usize),
}

pub fn pad_save(changed: bool, selected: i32, pad_count: usize) -> PadSave {
    if !changed || selected == -1 {
        return PadSave::Unchanged;
    }
    if selected == 0 {
        return PadSave::Default;
    }
    let index = selected - 1;
    if index >= 0 && (index as usize) < pad_count {
        PadSave::Pad(index as usize)
    } else {
        PadSave::Unchanged
    }
}

/// The setting that keeps one field of the pad of a player.
pub fn pad_setting_key(player: i32, field: &[u8]) -> Vec<u8> {
    [
        b"INPUT P".as_slice(),
        (player + 1).to_string().as_bytes(),
        field,
    ]
    .concat()
}

/// The label of a player in the page of the controllers: "P%i'S CONTROLLER".
pub fn player_title(player: i32, texts: &mut impl Texts) -> Vec<u8> {
    let template = texts.label(tr("P%i'S CONTROLLER"));
    ui_texts::format_template(&template, &[Value::Int(player.wrapping_add(1))])
}

/// The name of the pad that a player chose when it is not connected.
pub fn missing_pad_label(chosen: &[u8], texts: &mut impl Texts) -> Vec<u8> {
    let not_connected = texts.label(tr("NOT CONNECTED"));
    let mut label = chosen.to_vec();
    label.extend_from_slice(b" (");
    label.extend_from_slice(&not_connected);
    label.push(b')');
    label
}

#[cfg(test)]
mod tests {
    use super::*;

    const fn input(kind: Kind, id: i32, value: i32) -> Input {
        Input {
            kind: kind as i32,
            id,
            value,
        }
    }

    #[test]
    fn same_input() {
        let left = input(Kind::Axis, 0, -1);
        assert!(left.is(&input(Kind::Axis, 0, -1)) && left.is(&input(Kind::Axis, 0, 0)));
        assert!(!left.is(&input(Kind::Axis, 0, 1)) && !left.is(&input(Kind::Axis, 1, -1)));
        // A diagonal is two directions
        let up = input(Kind::Hat, 0, 1);
        assert!(up.is(&input(Kind::Hat, 0, 3)) && !up.is(&input(Kind::Hat, 0, 2)));
        let button = input(Kind::Button, 3, 1);
        assert!(button.is(&input(Kind::Button, 3, 0)) && !button.is(&input(Kind::Axis, 3, 1)));
    }

    fn read(mapping: &str, is_a_south: bool) -> (Vec<(String, Input)>, Vec<Vec<u8>>) {
        let (mut inputs, mut unknown) = (Vec::new(), Vec::new());
        let add = |name: &str, input| inputs.push((name.to_owned(), input));
        read_sdl(mapping.as_bytes(), is_a_south, add, |name| {
            unknown.push(name.to_vec());
        });
        (inputs, unknown)
    }

    #[test]
    fn sdl_mapping() {
        let mapping = "0300,Pad,a:b0,dpup:h0.1,leftx:a0,lefttrigger:a2,righttrigger:-a5,odd:b9,guide:b8,x:,y:h1,platform:Linux,";
        let (inputs, unknown) = read(mapping, false);
        let expected = [
            ("b", input(Kind::Button, 0, 1)),
            ("up", input(Kind::Hat, 0, 1)),
            ("joystick1left", input(Kind::Axis, 0, -1)),
            ("l2", input(Kind::Axis, 2, 1)),
            ("r2", input(Kind::Axis, 5, -1)),
        ];
        assert_eq!(
            inputs,
            expected.map(|(name, input)| (name.to_owned(), input))
        );
        assert_eq!(unknown, [b"odd"]);
        assert_eq!(read("a:b0", true).0[0].0, "a");
    }

    #[test]
    fn inverted_axes() {
        let (inputs, _) = read("lefty:a3~,righttrigger:a5~", false);
        assert_eq!(inputs[0].1, input(Kind::Axis, 3, 1));
        assert_eq!(inputs[1].1, input(Kind::Axis, 5, -1));
    }

    #[test]
    fn axes() {
        let mut previous = 0;
        assert_eq!(axis_direction(20000, 0, &mut previous), None);
        assert_eq!(axis_direction(30000, 0, &mut previous), Some(1));
        assert_eq!(axis_direction(32000, 0, &mut previous), None);
        assert_eq!(axis_direction(0, 0, &mut previous), Some(0));
        // A trigger at rest at the end of its axis
        assert_eq!(axis_direction(-32768, -32768, &mut previous), None);
        assert_eq!(axis_direction(0, -32768, &mut previous), Some(1));
    }

    fn pad<'a>(path: &'a str, name: &'a str, guid: &'a str, index: i32) -> Pad<'a> {
        Pad {
            path: path.as_bytes(),
            name: name.as_bytes(),
            guid: guid.as_bytes(),
            index,
        }
    }

    fn choice<'a>(path: &'a str, name: &'a str, guid: &'a str) -> Choice<'a> {
        Choice {
            path: path.as_bytes(),
            name: name.as_bytes(),
            guid: guid.as_bytes(),
        }
    }

    #[test]
    fn players() {
        let pads = [
            pad("/c", "Xbox", "1", 0),
            pad("/b", "Sony", "2", 1),
            pad("/a", "Xbox", "3", 2),
        ];
        let none = choice("", "", "");
        assert_eq!(assign(&pads, &[none; 4]), [Some(2), Some(1), Some(0), None]);
        let choices = [choice("", "Xbox", "9"), none, choice("/a", "", "")];
        assert_eq!(assign(&pads, &choices), [Some(0), Some(1), Some(2)]);
        let choices = [none, choice("", "Xbox", "1")];
        assert_eq!(assign(&pads, &choices), [Some(2), Some(0)]);
        // Only the ones that were chosen: by the place, the model, or the name
        let choices = [none, choice("/b", "Xbox", "1"), choice("/z", "Xbox", "1")];
        assert_eq!(chosen(&pads, &choices), [None, Some(1), Some(0)]);
        assert_eq!(chosen(&pads[1..2], &choices), [None, Some(0), None]);
        // The players 3 and 4 have the only pads
        let choices = [none, none, choice("/c", "", ""), choice("/b", "", "")];
        assert_eq!(assign(&pads[..2], &choices), [Some(1), Some(0), None, None]);
    }
}

#[cfg(test)]
mod controller_pages_tests {
    use super::*;

    #[test]
    fn a_missing_pad_keeps_its_name() {
        assert!(!player_missing(0, b"DEFAULT"));
        assert!(!player_missing(-1, b"DEFAULT"));
        assert!(!player_missing(-1, b""));
        assert!(player_missing(-1, b"Xbox 360"));
        assert!(!player_missing(2, b"Xbox 360"));
        assert!(player_default_selected(-1, false));
        assert!(!player_default_selected(-1, true));
        assert!(!player_default_selected(0, false));
        assert!(player_pad_selected(0, 0));
        assert!(player_pad_selected(2, 2));
        assert!(!player_pad_selected(0, 2));
        assert!(!player_pad_selected(2, 0));
        assert!(!player_pad_selected(-1, 0));
        assert_eq!(pad_label(2, b"Xbox"), b"#2 Xbox");
        assert_eq!(pad_label(0, b""), b"#0 ");
    }

    #[test]
    fn what_is_saved_for_a_player() {
        assert_eq!(pad_save(false, 2, 3), PadSave::Unchanged);
        assert_eq!(pad_save(true, -1, 3), PadSave::Unchanged);
        assert_eq!(pad_save(true, 0, 3), PadSave::Default);
        assert_eq!(pad_save(true, 2, 3), PadSave::Pad(1));
        assert_eq!(pad_save(true, 4, 3), PadSave::Unchanged);
        assert_eq!(pad_save(true, 1, 3), PadSave::Pad(0));
        assert_eq!(pad_setting_key(0, b"PATH"), b"INPUT P1PATH");
        assert_eq!(pad_setting_key(3, b"GUID"), b"INPUT P4GUID");
    }

    struct PadTexts;

    impl Texts for PadTexts {
        fn translate(&mut self, text: &[u8], is_translated: bool) -> Vec<u8> {
            if is_translated {
                match text {
                    b"P%i'S CONTROLLER" => b"MANETTE J%i".to_vec(),
                    b"NOT CONNECTED" => b"NON CONNECTEE".to_vec(),
                    _ => text.to_vec(),
                }
            } else {
                text.to_vec()
            }
        }

        fn plural(&mut self, _plural: crate::ui_texts::Plural, _count: i32) -> Vec<u8> {
            unreachable!()
        }

        fn joystick(&mut self, text: &[u8]) -> Vec<u8> {
            text.to_vec()
        }
    }

    #[test]
    fn the_labels_of_the_players() {
        let mut texts = PadTexts;
        assert_eq!(player_title(0, &mut texts), b"MANETTE J1");
        assert_eq!(player_title(6, &mut texts), b"MANETTE J7");
        assert_eq!(player_title(-1, &mut texts), b"MANETTE J0");
        assert_eq!(
            missing_pad_label(b"Xbox 360", &mut texts),
            "Xbox 360 (NON CONNECTEE)".as_bytes()
        );
        assert_eq!(
            missing_pad_label(b"a\0b", &mut texts),
            b"a\0b (NON CONNECTEE)"
        );
    }
}
