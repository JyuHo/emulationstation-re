// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

//! The remotes of the Wii in Dolphin, that the pads can replace.

use crate::config::{section, Section};
use crate::dolphin_pads::{
    devices, name, set_rumble, set_stick, DIRECTIONS, LEFT_STICK, RIGHT_STICK,
};
use crate::dolphin_profiles;
use crate::files::At;
use crate::gamepad::Control;
use crate::launch::Launch;
use es_utils::ini::Ini;
use std::path::Path;

/// The option of ES: true for the pads, false for the real remotes
pub fn is_emulated(launch: &Launch) -> bool {
    launch.settings.is_on("emulatedwiimotes", true)
}

fn set_buttons(keys: &mut Section, buttons: &[(&str, Control)]) {
    for (button, control) in buttons {
        keys.set(button, name(*control));
    }
}

/// The classic controller has its shoulders where the "Pro" one has its triggers
fn set_classic(keys: &mut Section, is_pro: bool) {
    keys.set("Extension", "Classic");
    set_buttons(
        keys,
        &[
            ("Classic/Buttons/A", Control::East),
            ("Classic/Buttons/B", Control::South),
            ("Classic/Buttons/X", Control::North),
            ("Classic/Buttons/Y", Control::West),
            ("Classic/Buttons/-", Control::Back),
            ("Classic/Buttons/+", Control::Start),
        ],
    );
    set_stick(keys, "Classic/D-Pad", DIRECTIONS);
    set_stick(keys, "Classic/Left Stick", LEFT_STICK);
    set_stick(keys, "Classic/Right Stick", RIGHT_STICK);
    let shoulders = [Control::LeftShoulder, Control::RightShoulder];
    let triggers = [Control::LeftTrigger, Control::RightTrigger];
    let ([l, r], [zl, zr]) = if is_pro {
        (shoulders, triggers)
    } else {
        (triggers, shoulders)
    };
    set_buttons(
        keys,
        &[
            ("Classic/Triggers/L", l),
            ("Classic/Triggers/R", r),
            ("Classic/Buttons/ZL", zl),
            ("Classic/Buttons/ZR", zr),
        ],
    );
}

/// The remote, held upright or on its side, alone or with its Nunchuk
fn set_remote(keys: &mut Section, mode: &[u8]) {
    let is_sideways = mode == b"side";
    let [a, b, one, two] = if is_sideways {
        [Control::West, Control::North, Control::South, Control::East]
    } else {
        [Control::South, Control::East, Control::West, Control::North]
    };
    set_buttons(
        keys,
        &[
            ("Buttons/A", a),
            ("Buttons/B", b),
            ("Buttons/1", one),
            ("Buttons/2", two),
            ("Buttons/-", Control::LeftShoulder),
            ("Buttons/+", Control::RightShoulder),
            ("Buttons/Home", Control::Back),
        ],
    );
    set_stick(keys, "D-Pad", DIRECTIONS);
    if is_sideways {
        keys.set("Options/Sideways Wiimote", "1");
    }
    if mode == b"in" {
        // it takes the left stick: the pointer is on the right one
        keys.set("Extension", "Nunchuk");
        set_buttons(
            keys,
            &[
                ("Nunchuk/Buttons/C", Control::LeftTrigger),
                ("Nunchuk/Buttons/Z", Control::RightTrigger),
            ],
        );
        set_stick(keys, "Nunchuk/Stick", LEFT_STICK);
        set_stick(keys, "IR", RIGHT_STICK);
        return;
    }
    keys.set("Extension", "None");
    set_stick(keys, "IR", LEFT_STICK);
    let directions = ["Forward", "Backward", "Left", "Right"];
    for (direction, control) in directions.iter().zip(RIGHT_STICK) {
        keys.set(&format!("Tilt/{direction}"), control);
    }
    // to shake it
    let trigger = if is_sideways {
        Control::LeftTrigger
    } else {
        Control::RightTrigger
    };
    for axis in ["Shake/X", "Shake/Y", "Shake/Z"] {
        keys.set(axis, name(trigger));
    }
}

pub fn configure(launch: &Launch, user: &Path, ini: &mut Ini) {
    let is_emulated = is_emulated(launch);
    let mode = launch.settings.text("controller_mode", "");
    let has_profiles = mode.is_empty() && launch.settings.is_on("use_pad_profiles", false);
    let profiles = user.at("Profiles/Wiimote");
    let devices = devices(launch);
    for player in 0..4 {
        let remote = format!("Wiimote{}", player + 1);
        ini.remove_section(remote.as_bytes());
        let mut keys = section(ini, &remote);
        let device = match devices.get(player) {
            _ if !is_emulated => {
                keys.set("Source", "2"); // a real one
                continue;
            }
            None => {
                keys.set("Source", "0");
                continue;
            }
            Some(device) => device,
        };
        keys.set("Source", "1").set("Device", device.text());
        if has_profiles && dolphin_profiles::apply(ini, &remote, &profiles, device) {
            continue;
        }
        let mut keys = section(ini, &remote);
        if matches!(mode, b"cc" | b"pro") {
            set_classic(&mut keys, mode == b"pro");
        } else {
            set_remote(&mut keys, mode);
            set_rumble(launch, &mut keys);
        }
    }
}
