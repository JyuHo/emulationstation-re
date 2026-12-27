//! The page that gives keys of the keyboard to the buttons of a pad: its rows, and what changes in the mappings of a player.

use crate::keyboard::Mapping;
use crate::text::{split_any, trim};
use std::collections::BTreeSet;

/// A button of a pad, as the page shows it.
#[derive(Debug, PartialEq, Eq)]
pub struct Button {
    pub name: &'static str,
    /// To translate with the context "joystick". Nothing for the buttons whose place depends on the settings of ES, that
    /// has their name and their picture.
    pub label: &'static str,
    pub picture: &'static str,
}

const fn button(name: &'static str, label: &'static str, picture: &'static str) -> Button {
    Button {
        name,
        label,
        picture,
    }
}

const HOTKEY: &Button = &BUTTONS[BUTTONS.len() - 1];

/// In the order of the page. The hotkey is only there with another button.
pub const BUTTONS: [Button; 25] = [
    button("up", "D-PAD UP", ":/help/dpad_up.svg"),
    button("down", "D-PAD DOWN", ":/help/dpad_down.svg"),
    button("left", "D-PAD LEFT", ":/help/dpad_left.svg"),
    button("right", "D-PAD RIGHT", ":/help/dpad_right.svg"),
    button("start", "START", ":/help/button_start.svg"),
    button("select", "SELECT", ":/help/button_select.svg"),
    button("a", "", ""),
    button("b", "", ""),
    button("x", "NORTH", ":/help/buttons_north.svg"),
    button("y", "WEST", ":/help/buttons_west.svg"),
    button("joystick1up", "LEFT ANALOG UP", ":/help/analog_up.svg"),
    button(
        "joystick1down",
        "LEFT ANALOG DOWN",
        ":/help/analog_down.svg",
    ),
    button(
        "joystick1left",
        "LEFT ANALOG LEFT",
        ":/help/analog_left.svg",
    ),
    button(
        "joystick1right",
        "LEFT ANALOG RIGHT",
        ":/help/analog_right.svg",
    ),
    button("joystick2up", "RIGHT ANALOG UP", ":/help/analog_up.svg"),
    button(
        "joystick2down",
        "RIGHT ANALOG DOWN",
        ":/help/analog_down.svg",
    ),
    button(
        "joystick2left",
        "RIGHT ANALOG LEFT",
        ":/help/analog_left.svg",
    ),
    button(
        "joystick2right",
        "RIGHT ANALOG RIGHT",
        ":/help/analog_right.svg",
    ),
    button("pageup", "LEFT SHOULDER", ":/help/button_l.svg"),
    button("pagedown", "RIGHT SHOULDER", ":/help/button_r.svg"),
    button("l2", "LEFT TRIGGER", ":/help/button_lt.svg"),
    button("r2", "RIGHT TRIGGER", ":/help/button_rt.svg"),
    button("l3", "LEFT STICK PRESS", ":/help/analog_thumb.svg"),
    button("r3", "RIGHT STICK PRESS", ":/help/analog_thumb.svg"),
    button("hotkey", "HOTKEY", ":/help/button_hotkey.svg"),
];

/// The buttons that the page always shows with the hotkey.
const WITH_HOTKEY: [&str; 5] = ["start", "a", "b", "x", "y"];

fn find(name: &[u8]) -> Option<&'static Button> {
    BUTTONS.iter().find(|button| button.name.as_bytes() == name)
}

/// The buttons of a name of the page: `hotkey + start`.
fn triggers(name: &[u8]) -> BTreeSet<Vec<u8>> {
    let mut found = BTreeSet::new();
    split_any(name, b" +", true, |part| {
        let part = trim(part);
        if !part.is_empty() {
            found.insert(part.to_vec());
        }
    });
    found
}

#[derive(Debug, PartialEq, Eq)]
pub struct Row {
    /// What `change` waits for.
    pub name: Vec<u8>,
    /// Several for a combination: the hotkey first.
    pub buttons: Vec<&'static Button>,
    /// The place of its mapping, if it has one.
    pub mapping: Option<usize>,
}

impl Row {
    fn new(names: &[&[u8]], mapping: Option<usize>) -> Self {
        Self {
            name: names.join(b" + ".as_slice()),
            buttons: names.iter().filter_map(|name| find(name)).collect(),
            mapping,
        }
    }

    pub fn is_combination(&self) -> bool {
        self.buttons.len() > 1
    }
}

/// The stick that moves the mouse: `joystick1`, `joystick2`, or nothing.
pub fn mouse(mappings: &[Mapping]) -> &[u8] {
    let mouse = mappings.iter().filter(|mapping| mapping.kind == b"mouse");
    let mut sticks = mouse.filter_map(|mapping| mapping.triggers.first());
    sticks.next().map_or(b"", Vec::as_slice)
}

/// The rows of the page: the buttons, then the combinations. Only those that have a key if nothing can be changed.
pub fn rows(mappings: &[Mapping], is_editable: bool) -> Vec<Row> {
    let mouse = mouse(mappings);
    let is_for = |mapping: &Mapping, names: &[&[u8]]| {
        let triggers = &mapping.triggers;
        triggers.len() == names.len() && names.iter().all(|name| triggers.contains(*name))
    };
    let place = |names: &[&[u8]]| mappings.iter().position(|mapping| is_for(mapping, names));
    let hotkey = HOTKEY.name.as_bytes();
    let single = BUTTONS.iter().map(|button| vec![button.name.as_bytes()]);
    let double = WITH_HOTKEY.iter().map(|name| vec![hotkey, name.as_bytes()]);
    let known: Vec<Vec<&[u8]>> = single
        .filter(|names| names[0] != hotkey)
        .filter(|names| mouse.is_empty() || !names[0].starts_with(mouse))
        .chain(double)
        .collect();

    let others = mappings.iter().enumerate().filter(|(_, mapping)| {
        mapping.triggers.len() > 1 && !known.iter().any(|names| is_for(mapping, names))
    });
    let others = others.map(|(at, mapping)| {
        let mut names: Vec<&[u8]> = mapping.triggers.iter().map(Vec::as_slice).collect();
        names.sort_by_key(|name| *name != hotkey);
        Row::new(&names, Some(at))
    });
    let known = known.iter().map(|names| Row::new(names, place(names)));
    known
        .chain(others)
        .filter(|row| !row.buttons.is_empty())
        .filter(|row| {
            is_editable
                || row
                    .mapping
                    .is_some_and(|at| !mappings[at].targets.is_empty())
        })
        .collect()
}

/// What the user does with a row.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Change {
    /// Without keys, the mapping goes.
    Keys(BTreeSet<Vec<u8>>),
    Description(Vec<u8>),
}

/// Changes the mapping of a row. False if nothing is different.
pub fn change(mappings: &mut Vec<Mapping>, name: &[u8], change: Change) -> bool {
    let triggers = triggers(name);
    if triggers.is_empty() {
        return false;
    }
    let place = mappings
        .iter()
        .position(|mapping| mapping.triggers == triggers);
    match (place, change) {
        (Some(place), Change::Keys(keys)) if keys.is_empty() => {
            mappings.remove(place);
            true
        }
        (Some(place), Change::Keys(keys)) => {
            let is_changed = mappings[place].targets != keys;
            mappings[place].targets = keys;
            is_changed
        }
        (Some(place), Change::Description(text)) => {
            let is_changed = mappings[place].description != text;
            mappings[place].description = text;
            is_changed
        }
        (None, Change::Keys(targets)) if !targets.is_empty() => {
            mappings.push(Mapping {
                triggers,
                kind: b"key".to_vec(),
                targets,
                ..Mapping::default()
            });
            true
        }
        (None, _) => false,
    }
}

/// Moves the mouse with a stick, or not any more without a name. The stick then gives no key. False if nothing is
/// different.
pub fn set_mouse(mappings: &mut Vec<Mapping>, stick: &[u8]) -> bool {
    if mouse(mappings) == stick {
        return false;
    }
    mappings.retain(|mapping| {
        let is_from_stick = |name: &Vec<u8>| !stick.is_empty() && name.starts_with(stick);
        let is_replaced = mapping.kind == b"key" && mapping.triggers.iter().any(is_from_stick);
        mapping.kind != b"mouse" && !is_replaced
    });
    if !stick.is_empty() {
        mappings.push(Mapping {
            triggers: [stick.to_vec()].into(),
            kind: b"mouse".to_vec(),
            ..Mapping::default()
        });
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    fn set(names: &[&str]) -> BTreeSet<Vec<u8>> {
        names.iter().map(|name| name.as_bytes().to_vec()).collect()
    }

    fn key(triggers: &[&str], target: &str) -> Mapping {
        Mapping {
            triggers: set(triggers),
            kind: b"key".to_vec(),
            targets: set(&[target]),
            ..Mapping::default()
        }
    }

    fn names(rows: &[Row]) -> Vec<String> {
        let name = |row: &Row| String::from_utf8(row.name.clone()).unwrap();
        rows.iter().map(name).collect()
    }

    #[test]
    fn all_the_buttons_can_be_changed() {
        let rows = rows(&[], true);
        assert_eq!(rows.len(), 24 + 5);
        assert_eq!(rows[0].name, b"up");
        assert_eq!(rows[24].name, b"hotkey + start");
        assert!(rows[24].is_combination() && !rows[23].is_combination());
        assert_eq!(rows[24].buttons[0], HOTKEY);
    }

    #[test]
    fn only_the_keys_are_seen_without_changes() {
        let mappings = [
            key(&["b"], "KEY_ENTER"),
            key(&["l2", "hotkey"], "KEY_F4"),
            key(&["hotkey", "start"], "KEY_ESC"),
            key(&["what", "ever"], "KEY_A"),
        ];
        let rows = rows(&mappings, false);
        assert_eq!(names(&rows), ["b", "hotkey + start", "hotkey + l2"]);
        assert_eq!(rows[2].mapping, Some(1));
        assert_eq!(rows[2].buttons.len(), 2);
    }

    #[test]
    fn a_stick_that_moves_the_mouse_is_not_shown() {
        let mut mappings = vec![
            key(&["joystick1up"], "KEY_UP"),
            key(&["joystick1up", "l2"], "KEY_A"),
            key(&["joystick2up"], "KEY_B"),
        ];
        assert!(set_mouse(&mut mappings, b"joystick1"));
        assert!(!set_mouse(&mut mappings, b"joystick1"));
        assert_eq!(mouse(&mappings), b"joystick1");
        assert_eq!(mappings.len(), 2);
        assert_eq!(rows(&mappings, true).len(), 20 + 5);
        assert!(set_mouse(&mut mappings, b""));
        assert_eq!(mappings, [key(&["joystick2up"], "KEY_B")]);
        assert!(!set_mouse(&mut mappings, b""));
    }

    #[test]
    fn a_mapping_is_made_changed_and_removed() {
        let mut mappings = Vec::new();
        let keys = |name| Change::Keys(set(&[name]));
        assert!(!change(
            &mut mappings,
            b"b",
            Change::Description(b"x".into())
        ));
        assert!(change(&mut mappings, b"hotkey + b", keys("KEY_A")));
        assert_eq!(mappings, [key(&["b", "hotkey"], "KEY_A")]);
        assert!(!change(&mut mappings, b"b+hotkey", keys("KEY_A")));
        assert!(change(&mut mappings, b"hotkey + b", keys("KEY_B")));
        let quit = Change::Description(b"Quit".to_vec());
        assert!(change(&mut mappings, b"hotkey + b", quit.clone()));
        assert!(!change(&mut mappings, b"hotkey + b", quit));
        let nothing = Change::Keys(BTreeSet::new());
        assert!(!change(&mut mappings, b"b", nothing.clone()));
        assert!(!change(&mut mappings, b" + ", keys("KEY_B")));
        assert!(change(&mut mappings, b"hotkey + b", nothing));
        assert!(mappings.is_empty());
    }
}
