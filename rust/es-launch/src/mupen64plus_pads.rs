// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_mupen64plus), Copyright (c) 2026 The Batocera Team.

//! The pads of `Mupen64Plus`: each control of the Nintendo 64 is given as "`button(1)`", "`hat(0 Up)`" or "`axis(2+)`".

use crate::config::section;
use crate::gamepad::{Input, Kind};
use crate::launch::{Launch, Pad, Settings};
use crate::mupen64plus::on;
use es_utils::ini::Ini;
use es_utils::numbers::leading_double;
use std::collections::BTreeMap;

/// The controls of the console, in the order of the file
const CONTROLS: [&str; 18] = [
    "Mempak switch",
    "Rumblepak switch",
    "A Button",
    "B Button",
    "Start",
    "L Trig",
    "R Trig",
    "Z Trig",
    "DPad U",
    "DPad D",
    "DPad R",
    "DPad L",
    "X Axis",
    "Y Axis",
    "C Button U",
    "C Button D",
    "C Button L",
    "C Button R",
];

/// The inputs of ES, with their control for most pads and for those of the shape of a Nintendo 64 one
const LAYOUTS: [(&str, &str, &str); 24] = [
    ("l3", "Mempak switch", "Mempak switch"),
    ("r3", "Rumblepak switch", "Rumblepak switch"),
    ("a", "C Button R", "B Button"),
    ("b", "A Button", "A Button"),
    ("x", "C Button U", "C Button U"),
    ("y", "B Button", "C Button L"),
    ("start", "Start", "Start"),
    ("select", "", "Z Trig"),
    ("pageup", "L Trig", "L Trig"),
    ("pagedown", "R Trig", "R Trig"),
    ("l2", "Z Trig", "C Button D"),
    ("r2", "", "C Button R"),
    ("up", "DPad U", "DPad U"),
    ("down", "DPad D", "DPad D"),
    ("right", "DPad R", "DPad R"),
    ("left", "DPad L", "DPad L"),
    ("joystick1up", "Y Axis", "Y Axis"),
    ("joystick1down", "Y Axis", "Y Axis"),
    ("joystick1left", "X Axis", "X Axis"),
    ("joystick1right", "X Axis", "X Axis"),
    ("joystick2up", "C Button U", ""),
    ("joystick2down", "C Button D", ""),
    ("joystick2left", "C Button L", ""),
    ("joystick2right", "C Button R", ""),
];

/// Some adapters have the GUID of a Nintendo 64 pad: the name has to be right too
const N64_GUIDS: [&[u8]; 5] = [
    b"050000007e0500001920000001800000",
    b"05000000c82d00006928000000010000",
    b"030000007e0500001920000011810000",
    b"05000000c82d00001930000001000000",
    b"03000000c82d00001930000011010000",
];
const N64_NAMES: [&[u8]; 5] = [
    b"N64 Controller",
    b"Nintendo Co., Ltd. N64 Controller",
    b"8BitDo N64 Modkit",
    b"8BitDo 64 BT",
    b"8BitDo 8BitDo 64 Bluetooth Controller",
];

/// The options of the four players, in full: `check_es_features.py` looks for them
const LAYOUT: [&str; 4] = [
    "mupen64-controller1",
    "mupen64-controller2",
    "mupen64-controller3",
    "mupen64-controller4",
];
const SENSITIVITY: [&str; 4] = [
    "mupen64-sensitivity1",
    "mupen64-sensitivity2",
    "mupen64-sensitivity3",
    "mupen64-sensitivity4",
];
const DEADZONE: [&str; 4] = [
    "mupen64-deadzone1",
    "mupen64-deadzone2",
    "mupen64-deadzone3",
    "mupen64-deadzone4",
];

fn option<'a>(settings: &Settings<'a>, names: [&str; 4], player: i32) -> Option<&'a [u8]> {
    let number = usize::try_from(player).ok()?.checked_sub(1)?;
    settings.get(names.get(number)?)
}

/// A number for an axis, that goes to 32768: the same for both directions
fn axis_size(text: Option<&[u8]>, size: impl Fn(f64) -> f64, usual: f64) -> String {
    let (value, length) = leading_double(text.unwrap_or_default());
    let is_right = length > 0 && value.is_finite();
    let size = (32768.0 * size(if is_right { value } else { usual })).round() as i64;
    format!("{size},{size}")
}

/// The control of an input. Without a left trigger, its control is on the left shoulder. Without a left stick, the
/// directions do what it would: more games use it.
fn control(pad: &Pad, is_n64: bool, name: &[u8]) -> &'static str {
    let has_stick = pad.input("joystick1up").is_some();
    let name: &[u8] = match name {
        b"pageup" if pad.input("l2").is_none() => b"l2",
        b"up" if !has_stick => b"joystick1up",
        b"down" if !has_stick => b"joystick1down",
        b"left" if !has_stick => b"joystick1left",
        b"right" if !has_stick => b"joystick1right",
        _ => name,
    };
    let mut layouts = LAYOUTS.iter();
    let found = layouts.find(|(input, ..)| input.as_bytes() == name);
    found.map_or("", |(_, usual, n64)| if is_n64 { n64 } else { usual })
}

/// The number of the button on the other side, when both are for one axis. It is written with the first one only.
fn other_side(pad: &Pad, name: &[u8]) -> Option<Option<i32>> {
    let other = match name {
        b"up" => "down",
        b"left" => "right",
        b"joystick1up" => "joystick1down",
        b"joystick1left" => "joystick1right",
        _ => return None,
    };
    let input = pad.input(other).filter(|i| i.kind == Kind::Button);
    Some(input.map(|input| input.id))
}

/// An input for a control, or nothing when it is written with another one
fn binding(pad: &Pad, input: &Input, control: &str) -> Option<String> {
    let is_axis = matches!(control, "X Axis" | "Y Axis");
    let id = input.id;
    Some(match input.kind {
        Kind::Button if is_axis => match other_side(pad, input.name)? {
            Some(other) => format!("button({id}, {other})"),
            None => format!("button({id})"),
        },
        Kind::Button => format!("button({id})"),
        Kind::Hat => match (input.value, is_axis) {
            (1, true) => format!("hat({id} Up Down)"),
            (8, true) => format!("hat({id} Left Right)"),
            (_, true) => return None,
            (1, _) => format!("hat({id} Up)"),
            (2, _) => format!("hat({id} Right)"),
            (4, _) => format!("hat({id} Down)"),
            (8, _) => format!("hat({id} Left)"),
            _ => return None,
        },
        Kind::Axis => {
            let (sign, other) = if input.value < 0 {
                ('-', '+')
            } else {
                ('+', '-')
            };
            // ES has the directions up and left of a stick
            let is_first = input.name.ends_with(b"up") || input.name.ends_with(b"left");
            match is_axis {
                true if is_first => format!("axis({id}{sign},{id}{other})"),
                true => return None,
                false => format!("axis({id}{sign})"),
            }
        }
        Kind::Key => return None,
    })
}

/// The controls of the console that this pad has. Several inputs can be for the same one.
fn bindings(launch: &Launch, pad: &Pad) -> BTreeMap<&'static str, String> {
    let layout = option(&launch.settings, LAYOUT, pad.player);
    let is_n64 = layout.is_some_and(|layout| layout != b"retropad")
        || N64_GUIDS.contains(&pad.guid) && N64_NAMES.contains(&pad.name);

    let mut inputs: BTreeMap<&[u8], Input> = BTreeMap::new();
    inputs.extend(pad.inputs.iter().map(|input| (input.name, *input)));
    // ES only has two directions of the right stick
    for (first, other) in [
        ("joystick2up", "joystick2down"),
        ("joystick2left", "joystick2right"),
    ] {
        if let Some(input) = pad.input(first).filter(|i| i.kind == Kind::Axis) {
            let (name, value) = (other.as_bytes(), -input.value);
            let opposite = Input {
                name,
                value,
                ..*input
            };
            inputs.entry(name).or_insert(opposite);
        }
    }

    let mut found: BTreeMap<&str, String> = BTreeMap::new();
    for input in inputs.values() {
        let control = control(pad, is_n64, input.name);
        if control.is_empty() {
            continue;
        }
        if let Some(binding) = binding(pad, input, control) {
            let text = found.entry(control).or_default();
            if !text.is_empty() {
                text.push(' ');
            }
            *text += &binding;
        }
    }
    found
}

pub fn configure(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    for port in 1..=4 {
        let name = format!("Input-SDL-Control{port}");
        let mut keys = section(ini, &name);
        keys.set("Version", "2");
        let Some(pad) = launch.pads.get(port - 1) else {
            keys.set("plugged", "False");
            continue;
        };
        // its reader of files does not know UTF-8
        let name: Vec<u8> = pad.name.iter().copied().filter(u8::is_ascii).collect();
        let deadzone = axis_size(option(settings, DEADZONE, pad.player), |value| value, 0.01);
        // a higher peak makes the stick less sensitive
        let peak = axis_size(
            option(settings, SENSITIVITY, pad.player),
            |value| 2.0 - value,
            1.0,
        );
        keys.set("mode", "0") // all by hand
            .set_number("device", pad.index.max(0))
            .set("name", [b"\"", &name[..], b"\""].concat())
            .set("plugged", on(true))
            .set("plugin", "2") // memory pak
            .set("mouse", on(false))
            .set("AnalogDeadzone", deadzone)
            .set("AnalogPeak", peak);
        let bindings = bindings(launch, pad);
        for control in CONTROLS {
            let binding = bindings.get(control);
            let text = binding.map_or(String::new(), |text| format!("\"{text}\""));
            keys.set(control, text);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::launch;
    use std::path::Path;

    #[test]
    fn a_pad_without_a_stick_moves_with_its_directions() {
        let launch = launch("mupen64plus", "/roms/a.z64", Path::new("/c"));
        let button = |name, id| Input {
            name,
            kind: Kind::Button,
            id,
            value: 1,
        };
        let pad = Pad {
            player: 1,
            index: 0,
            guid: b"",
            name: b"",
            device: b"",
            udev: None,
            mapping: b"",
            inputs: vec![
                button(b"down", 2),
                button(b"pageup", 3),
                button(b"up", 1),
                button(b"y", 4),
            ],
        };
        let found = bindings(&launch, &pad);
        let expected = [
            ("B Button", "button(4)"),
            ("Y Axis", "button(1, 2)"),
            ("Z Trig", "button(3)"),
        ];
        assert!(found.iter().map(|(k, v)| (*k, &v[..])).eq(expected));
    }
}
