// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.devices.controller), Copyright (c) 2026 The Batocera Team.

//! The pads of the emulators that name the controls of SDL, as "SDL-0/DPadUp": `DuckStation` and `PCSX2`.

use crate::config::section;
use crate::gamepad::{hotkey, Control, HOTKEYS};
use crate::launch::Launch;
use es_utils::ini::Ini;

/// The name of a control. Those of the bottom, right, left and top buttons are not the same everywhere.
fn name(control: Control, faces: [&'static str; 4]) -> &'static str {
    match control {
        Control::South => faces[0],
        Control::East => faces[1],
        Control::West => faces[2],
        Control::North => faces[3],
        Control::Back => "Back",
        Control::Guide => "Guide",
        Control::Start => "Start",
        Control::LeftStick => "LeftStick",
        Control::RightStick => "RightStick",
        Control::LeftShoulder => "LeftShoulder",
        Control::RightShoulder => "RightShoulder",
        Control::DPadUp => "DPadUp",
        Control::DPadDown => "DPadDown",
        Control::DPadLeft => "DPadLeft",
        Control::DPadRight => "DPadRight",
        Control::LeftTrigger => "+LeftTrigger",
        Control::RightTrigger => "+RightTrigger",
    }
}

/// Writes the hotkeys: that of the first player held with another control, or the keyboard without a pad. `actions`
/// has their names in the order of `HOTKEYS`, empty for what the emulator cannot do.
pub fn write_hotkeys(
    launch: &Launch,
    ini: &mut Ini,
    faces: [&'static str; 4],
    actions: [&str; 10],
    keyboard: &[(&str, &str)],
) {
    ini.remove_section(b"Hotkeys");
    let mut keys = section(ini, "Hotkeys");
    let Some(pad) = launch.first_pad() else {
        for (action, key) in keyboard {
            keys.set(action, key);
        }
        return;
    };
    let index = pad.index;
    let held = name(hotkey(&pad.inputs), faces);
    for (action, control) in actions.iter().zip(HOTKEYS) {
        if !action.is_empty() {
            let pressed = name(control, faces);
            keys.set(
                action,
                format!("SDL-{index}/{held} & SDL-{index}/{pressed}"),
            );
        }
    }
}
