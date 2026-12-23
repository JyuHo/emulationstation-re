// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.rpcs3), Copyright (c) 2026 The Batocera Team.

//! The pads of RPCS3. It reads them with SDL, and can use those of Sony by itself when the player asks for it.

use crate::launch::{Launch, Pad};
use crate::sony;
use es_utils::yaml::{quote, Yaml};
use std::collections::BTreeMap;

/// The buttons of the console, with those of SDL
const SDL_BUTTONS: &[(&str, &str)] = &[
    ("Left Stick Left", "LS X-"),
    ("Left Stick Down", "LS Y-"),
    ("Left Stick Right", "LS X+"),
    ("Left Stick Up", "LS Y+"),
    ("Right Stick Left", "RS X-"),
    ("Right Stick Down", "RS Y-"),
    ("Right Stick Right", "RS X+"),
    ("Right Stick Up", "RS Y+"),
    ("Start", "Start"),
    ("Select", "Back"),
    ("PS Button", "Guide"),
    ("Square", "West"),
    ("Cross", "South"),
    ("Circle", "East"),
    ("Triangle", "North"),
    ("Left", "Left"),
    ("Down", "Down"),
    ("Right", "Right"),
    ("Up", "Up"),
    ("R1", "RB"),
    ("R2", "RT"),
    ("R3", "RS"),
    ("L1", "LB"),
    ("L2", "LT"),
    ("L3", "LS"),
];

/// The same ones, on a pad of Sony
const SONY_BUTTONS: &[(&str, &str)] = &[
    ("Left Stick Left", "LS X-"),
    ("Left Stick Down", "LS Y-"),
    ("Left Stick Right", "LS X+"),
    ("Left Stick Up", "LS Y+"),
    ("Right Stick Left", "RS X-"),
    ("Right Stick Down", "RS Y-"),
    ("Right Stick Right", "RS X+"),
    ("Right Stick Up", "RS Y+"),
    ("Start", "Options"),
    ("Select", "Share"),
    ("PS Button", "PS Button"),
    ("Square", "Square"),
    ("Cross", "Cross"),
    ("Circle", "Circle"),
    ("Triangle", "Triangle"),
    ("Left", "Left"),
    ("Down", "Down"),
    ("Right", "Right"),
    ("Up", "Up"),
    ("R1", "R1"),
    ("R2", "R2"),
    ("R3", "R3"),
    ("L1", "L1"),
    ("L2", "L2"),
    ("L3", "L3"),
];

/// Without a button
const UNUSED: [&str; 6] = [
    "IR Nose",
    "IR Tail",
    "IR Left",
    "IR Right",
    "Tilt Left",
    "Tilt Right",
];

const SENSORS: [(&str, &str); 4] = [
    ("Motion Sensor X", "X"),
    ("Motion Sensor Y", "Y"),
    ("Motion Sensor Z", "Z"),
    ("Motion Sensor G", "RY"),
];

enum Value {
    Both(&'static str),
    /// A key that only the pads of SDL have
    Sdl(&'static str),
    /// For SDL, then for Sony
    Each(&'static str, &'static str),
    Rumble,
}

use Value::{Both, Each, Rumble, Sdl};

/// The other values that RPCS3 writes for a pad
const TUNING: &[(&str, Value)] = &[
    ("Pressure Intensity Button", Both("\"\"")),
    ("Pressure Intensity Percent", Both("50")),
    ("Pressure Intensity Toggle Mode", Both("false")),
    ("Pressure Intensity Deadzone", Sdl("0")),
    ("Analog Limiter Button", Sdl("\"\"")),
    ("Analog Limiter Toggle Mode", Sdl("false")),
    ("Left Stick Multiplier", Both("100")),
    ("Right Stick Multiplier", Both("100")),
    ("Left Stick Deadzone", Each("8000", "40")),
    ("Right Stick Deadzone", Each("8000", "40")),
    ("Left Stick Anti-Deadzone", Sdl("4259")),
    ("Right Stick Anti-Deadzone", Sdl("4259")),
    ("Left Trigger Threshold", Both("0")),
    ("Right Trigger Threshold", Both("0")),
    ("Left Pad Squircling Factor", Both("8000")),
    ("Right Pad Squircling Factor", Both("8000")),
    ("Color Value R", Both("0")),
    ("Color Value G", Both("0")),
    ("Color Value B", Both("20")),
    ("Blink LED when battery is below 20%", Both("true")),
    ("Use LED as a battery indicator", Both("false")),
    ("LED battery indicator brightness", Both("10")),
    ("Player LED enabled", Both("true")),
    ("Large Vibration Motor Multiplier", Rumble),
    ("Small Vibration Motor Multiplier", Rumble),
    ("Switch Vibration Motors", Both("false")),
    ("Mouse Movement Mode", Both("Relative")),
    ("Mouse Deadzone X Axis", Both("60")),
    ("Mouse Deadzone Y Axis", Both("60")),
    ("Mouse Acceleration X Axis", Both("200")),
    ("Mouse Acceleration Y Axis", Both("250")),
    ("Left Stick Lerp Factor", Both("100")),
    ("Right Stick Lerp Factor", Both("100")),
    ("Analog Button Lerp Factor", Both("100")),
    ("Trigger Lerp Factor", Both("100")),
    ("Device Class Type", Both("0")),
    ("Vendor ID", Both("1356")),
    ("Product ID", Both("616")),
];

/// The options of each player, in full: `build_es_features.py` looks for them
const OPTIONS: [(&str, &str); 7] = [
    ("rpcs3_controller1", "rpcs3_rumble1"),
    ("rpcs3_controller2", "rpcs3_rumble2"),
    ("rpcs3_controller3", "rpcs3_rumble3"),
    ("rpcs3_controller4", "rpcs3_rumble4"),
    ("rpcs3_controller5", "rpcs3_rumble5"),
    ("rpcs3_controller6", "rpcs3_rumble6"),
    ("rpcs3_controller7", "rpcs3_rumble7"),
];

/// The name of the pad for RPCS3, how it reads it, and whether that is with SDL
fn device(pad: &Pad, chosen: &[u8]) -> (Vec<u8>, &'static str, bool) {
    let kind = sony::kind(pad.guid).filter(|_| chosen == b"Sony");
    let (name, handler) = match kind {
        Some(sony::Kind::DualShock3) => ("DS3 Pad", "DualShock 3"),
        Some(sony::Kind::DualShock4) => ("DS4 Pad", "DualShock 4"),
        Some(sony::Kind::DualSense) => ("DualSense Pad", "DualSense"),
        None => {
            // the name that ES gives to SDL cannot have a comma
            let name = pad.name.iter();
            let name = name.map(|&c| if c == b',' { b'.' } else { c });
            return (name.collect(), "SDL", true);
        }
    };
    (name.into(), handler, false)
}

pub fn configure(launch: &Launch) -> Yaml {
    let settings = &launch.settings;
    let mut yaml = Yaml::parse(b"");
    // the pads with the same name have a number
    let mut counts: BTreeMap<Vec<u8>, i32> = BTreeMap::new();
    for ((pad, (option, rumble)), player) in launch.pads.iter().zip(OPTIONS).zip(1..) {
        let player = format!("Player {player} Input");
        let player = player.as_bytes();
        let (name, handler, is_sdl) = device(pad, settings.text(option, ""));
        let count = counts.entry(name.clone()).or_default();
        *count += 1;
        let number = format!("{}{count}", if is_sdl { " " } else { " #" });
        let name = [&name, number.as_bytes()].concat();
        yaml.set_raw(&[player, b"Handler"], &quote(handler.as_bytes()));
        yaml.set_raw(&[player, b"Device"], &quote(&name));

        let mut set = |key: &str, raw: &[u8]| {
            yaml.set_raw(&[player, b"Config", key.as_bytes()], raw);
        };
        let buttons = if is_sdl { SDL_BUTTONS } else { SONY_BUTTONS };
        for (button, control) in buttons {
            set(button, &quote(control.as_bytes()));
        }
        if is_sdl {
            for button in UNUSED {
                set(button, b"\"\"");
            }
        }
        for (sensor, axis) in SENSORS {
            let mut set = |key: &[u8], raw: &[u8]| {
                yaml.set_raw(&[player, b"Config", sensor.as_bytes(), key], raw);
            };
            let axis = if is_sdl { axis } else { "" };
            set(b"Axis", &quote(axis.as_bytes()));
            set(b"Mirrored", b"false");
            set(b"Shift", b"0");
        }

        let mut set = |key: &str, raw: &str| {
            yaml.set_raw(&[player, b"Config", key.as_bytes()], raw.as_bytes());
        };
        if is_sdl {
            set("Orientation Reset Button", "\"\"");
            set("Orientation Enabled", "false");
        }
        let has_rumble = settings.is_on(rumble, true);
        for (key, value) in TUNING {
            match value {
                Both(raw) => set(key, raw),
                Sdl(raw) if is_sdl => set(key, raw),
                Sdl(_) => {}
                Each(sdl, sony) => set(key, if is_sdl { sdl } else { sony }),
                Rumble => set(key, if has_rumble { "100" } else { "0" }),
            }
        }
        yaml.set_raw(&[player, b"Buddy Device"], b"\"\"");
    }
    yaml
}
