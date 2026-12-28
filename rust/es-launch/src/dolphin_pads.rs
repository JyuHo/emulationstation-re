// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

//! The pads of Dolphin: those of the `GameCube`, and the hotkeys.

use crate::config::{section, Section};
use crate::dolphin_profiles;
use crate::files::At;
use crate::gamepad::{hotkey, Control, HOTKEYS};
use crate::launch::Launch;
use es_utils::ini::Ini;
use std::path::Path;

/// The name of a control for Dolphin, that writes them between two "`"
pub fn name(control: Control) -> &'static str {
    match control {
        Control::South => "`Button S`",
        Control::East => "`Button E`",
        Control::West => "`Button W`",
        Control::North => "`Button N`",
        Control::Back => "`Back`",
        Control::Guide => "`Guide`",
        Control::Start => "`Start`",
        Control::LeftStick => "`Thumb L`",
        Control::RightStick => "`Thumb R`",
        Control::LeftShoulder => "`Shoulder L`",
        Control::RightShoulder => "`Shoulder R`",
        Control::DPadUp => "`Pad N`",
        Control::DPadDown => "`Pad S`",
        Control::DPadLeft => "`Pad W`",
        Control::DPadRight => "`Pad E`",
        Control::LeftTrigger => "`Trigger L`",
        Control::RightTrigger => "`Trigger R`",
    }
}

/// The directions up, down, left and right. The Y of a stick grows upwards.
pub const LEFT_STICK: [&str; 4] = ["`Left Y+`", "`Left Y-`", "`Left X-`", "`Left X+`"];
pub const RIGHT_STICK: [&str; 4] = ["`Right Y+`", "`Right Y-`", "`Right X-`", "`Right X+`"];
pub const DIRECTIONS: [&str; 4] = ["`Pad N`", "`Pad S`", "`Pad W`", "`Pad E`"];

pub fn set_stick(keys: &mut Section, stick: &str, controls: [&str; 4]) {
    for (direction, control) in ["Up", "Down", "Left", "Right"].iter().zip(controls) {
        keys.set(&format!("{stick}/{direction}"), control);
    }
}

pub fn set_rumble(launch: &Launch, keys: &mut Section) {
    if launch.settings.is_on("rumble", true) {
        keys.set("Rumble/Motor", "`Motor`");
    }
}

/// A pad, as Dolphin names it: "SDL/0/Pad"
pub struct Device {
    /// From 0 for the pads that have the same name, in the order of SDL
    pub number: i32,
    pub name: Vec<u8>,
}

impl Device {
    pub fn text(&self) -> Vec<u8> {
        [format!("SDL/{}/", self.number).as_bytes(), &self.name].concat()
    }
}

pub fn devices(launch: &Launch) -> Vec<Device> {
    // the name that ES gives to SDL cannot have a comma
    let name = |name: &[u8]| -> Vec<u8> {
        let name = name.iter();
        name.map(|&c| if c == b',' { b'.' } else { c }).collect()
    };
    let pads = launch.pads.iter();
    let devices = pads.map(|pad| {
        let text = name(pad.name);
        let others = launch.pads.iter();
        let same = others.filter(|other| other.index < pad.index && name(other.name) == text);
        Device {
            number: same.count() as i32,
            name: text,
        }
    });
    devices.collect()
}

/// An option of a player: `check_es_features.py` looks for its start
fn option<'a>(launch: &Launch<'a>, start: &str, player: usize, usual: &'a str) -> &'a [u8] {
    launch.settings.text(&format!("{start}{player}"), usual)
}

pub fn configure(launch: &Launch, user: &Path, ini: &mut Ini) {
    let has_profiles = launch.settings.is_on("use_pad_profiles", false);
    let profiles = user.at("Profiles/GCPad");
    for player in 1..=4 {
        ini.remove_section(format!("GCPad{player}").as_bytes());
    }
    for (device, player) in devices(launch).iter().zip(1..=4) {
        let pad = format!("GCPad{player}");
        section(ini, &pad).set("Device", device.text());
        if has_profiles && dolphin_profiles::apply(ini, &pad, &profiles, device) {
            continue;
        }
        let mut keys = section(ini, &pad);
        // A and B are where Nintendo has them
        for (button, control) in [
            ("Buttons/A", Control::East),
            ("Buttons/B", Control::South),
            ("Buttons/X", Control::North),
            ("Buttons/Y", Control::West),
        ] {
            keys.set(button, name(control));
        }
        keys.set("Buttons/Z", "`Shoulder R` | `Shoulder L`");
        for (button, control) in [
            ("Buttons/Start", Control::Start),
            ("Triggers/L", Control::LeftTrigger),
            ("Triggers/R", Control::RightTrigger),
            ("Triggers/L-Analog", Control::LeftTrigger),
            ("Triggers/R-Analog", Control::RightTrigger),
        ] {
            keys.set(button, name(control));
        }
        set_stick(&mut keys, "D-Pad", DIRECTIONS);
        set_stick(&mut keys, "Main Stick", LEFT_STICK);
        set_stick(&mut keys, "C-Stick", RIGHT_STICK);
        set_rumble(launch, &mut keys);

        let deadzone = option(launch, "deadzone_", player, "5.0");
        keys.set("Main Stick/Dead Zone", deadzone)
            .set("C-Stick/Dead Zone", deadzone);
        let sizes = match option(launch, "jsgate_size_", player, "") {
            b"smaller" => ["64.0", "56.0"],
            b"larger" => ["95.0", "88.0"],
            _ => continue,
        };
        keys.set("Main Stick/Gate Size", sizes[0])
            .set("C-Stick/Gate Size", sizes[1]);
    }
}

/// The hotkey of the first player held with another control, or the keyboard without a pad
pub fn hotkeys(launch: &Launch) -> Ini {
    // Either each save keeps the others, in the empty or the oldest of the ten slots, and the last one is loaded, even
    // from another day. Or both use the slot that the player selects.
    let is_incremental = launch.settings.is_on("incrementalsavestates", true);
    let [load, save] = if is_incremental {
        [
            "Load Last State/Load State Last 1",
            "Other State Hotkeys/Save Oldest State",
        ]
    } else {
        [
            "Load State/Load from Selected Slot",
            "Save State/Save to Selected Slot",
        ]
    };
    let mut ini = Ini::parse(b"");
    let mut keys = section(&mut ini, "Hotkeys");
    let Some(pad) = launch.first_pad() else {
        keys.set("Device", "XInput2/0/Virtual core pointer")
            .set("General/Exit", "Escape")
            .set("General/Toggle Pause", "F10")
            .set("General/Take Screenshot", "F9")
            .set(load, "F8")
            .set(save, "F5")
            .set(
                "Other State Hotkeys/Increase Selected State Slot",
                "@(Shift+F1)",
            )
            .set(
                "Other State Hotkeys/Decrease Selected State Slot",
                "@(Shift+F2)",
            )
            .set("Emulation Speed/Disable Emulation Speed Limit", "Tab");
        return ini;
    };
    let mut devices = devices(launch).into_iter().zip(&launch.pads);
    if let Some((device, _)) = devices.find(|(_, other)| std::ptr::eq(*other, pad)) {
        keys.set("Device", device.text());
    }
    // in the order of HOTKEYS; Dolphin cannot rewind
    let actions = [
        "General/Exit",
        "General/Toggle Pause",
        "General/Reset",
        load,
        save,
        "Other State Hotkeys/Increase Selected State Slot",
        "Other State Hotkeys/Decrease Selected State Slot",
        "",
        "Emulation Speed/Disable Emulation Speed Limit",
        "General/Take Screenshot",
    ];
    let held = name(hotkey(&pad.inputs));
    let actions = actions.iter().zip(HOTKEYS);
    for (action, control) in actions.filter(|(action, _)| !action.is_empty()) {
        keys.set(action, format!("@({held}+{})", name(control)));
    }
    ini
}
