// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-pcsx2, Copyright (c) 2026 The Batocera Team.

//! The pads of `PCSX2`.

use crate::config::section;
use crate::gamepad::guid_without_crc;
use crate::launch::Launch;
use crate::sdl_pads::write_hotkeys;
use es_utils::ini::Ini;

/// The controls of a `DualShock` 2, with those of SDL
const BINDINGS: &[(&str, &str)] = &[
    ("Up", "DPadUp"),
    ("Right", "DPadRight"),
    ("Down", "DPadDown"),
    ("Left", "DPadLeft"),
    ("Triangle", "FaceNorth"),
    ("Circle", "FaceEast"),
    ("Cross", "FaceSouth"),
    ("Square", "FaceWest"),
    ("Select", "Back"),
    ("Start", "Start"),
    ("L1", "LeftShoulder"),
    ("L2", "+LeftTrigger"),
    ("R1", "RightShoulder"),
    ("R2", "+RightTrigger"),
    ("L3", "LeftStick"),
    ("R3", "RightStick"),
    ("LUp", "-LeftY"),
    ("LRight", "+LeftX"),
    ("LDown", "+LeftY"),
    ("LLeft", "-LeftX"),
    ("RUp", "-RightY"),
    ("RRight", "+RightX"),
    ("RDown", "+RightY"),
    ("RLeft", "-RightX"),
    ("Analog", "Guide"),
    ("LargeMotor", "LargeMotor"),
    ("SmallMotor", "SmallMotor"),
];

const OPTIONS: &[(&str, &str)] = &[
    ("Type", "DualShock2"),
    ("InvertL", "0"),
    ("InvertR", "0"),
    ("Deadzone", "0"),
    ("AxisScale", "1.33"),
    ("TriggerDeadzone", "0"),
    ("TriggerScale", "1"),
    ("LargeMotorScale", "1"),
    ("SmallMotorScale", "1"),
    ("ButtonDeadzone", "0"),
    ("PressureModifier", "0.5"),
];

/// The pads of Sony that work better with the enhanced mode of SDL
const SONY_PADS: [&[u8]; 14] = [
    b"030000004c0500006802000011010000",
    b"030000004c0500006802000011810000",
    b"050000004c0500006802000000800000",
    b"050000004c0500006802000000000000",
    b"030000004c050000c405000011810000",
    b"050000004c050000c405000000810000",
    b"030000004c050000cc09000011010000",
    b"050000004c050000cc09000000010000",
    b"030000004c050000cc09000011810000",
    b"050000004c050000cc09000000810000",
    b"030000004c050000a00b000011010000",
    b"030000004c050000a00b000011810000",
    b"030000004c050000e60c000011810000",
    b"050000004c050000e60c000000810000",
];

const FACES: [&str; 4] = ["FaceSouth", "FaceEast", "FaceWest", "FaceNorth"];

/// In the order of `HOTKEYS`. `PCSX2` cannot rewind.
const ACTIONS: [&str; 10] = [
    "ShutdownVM",
    "OpenPauseMenu",
    "ResetVM",
    "LoadStateFromSlot",
    "SaveStateToSlot",
    "NextSaveStateSlot",
    "PreviousSaveStateSlot",
    "",
    "HoldTurbo",
    "Screenshot",
];

const KEYBOARD: &[(&str, &str)] = &[
    ("ShutdownVM", "Keyboard/Alt & Keyboard/F4"),
    ("OpenPauseMenu", "Keyboard/Escape"),
    ("LoadStateFromSlot", "Keyboard/F3"),
    ("SaveStateToSlot", "Keyboard/F1"),
    ("NextSaveStateSlot", "Keyboard/F2"),
    ("PreviousSaveStateSlot", "Keyboard/Shift & Keyboard/F2"),
    ("ToggleFrameLimit", "Keyboard/Shift & Keyboard/F4"),
    ("ToggleTurbo", "Keyboard/Tab"),
    ("Screenshot", "Keyboard/F8"),
];

pub fn configure(launch: &Launch, ini: &mut Ini) {
    let pads = &launch.pads;
    // a multitap on the first port for four players, on both for eight
    let multitap = launch.settings.text("pcsx2_multitap", "");
    let slots = match (multitap, pads.len()) {
        (b"8", 5..) => 8,
        (b"4" | b"8", 3..) => 4,
        _ => 2,
    };
    let is_sony = |guid| SONY_PADS.contains(&&guid_without_crc(guid)[..]);
    let has_sony = pads.iter().take(slots).any(|pad| is_sony(pad.guid));
    section(ini, "InputSources")
        .set_on("Keyboard", true)
        .set_on("Mouse", true)
        .set_on("SDL", true)
        .set_on("SDLControllerEnhancedMode", has_sony);
    section(ini, "Pad")
        .set_on("MultitapPort1", slots >= 4)
        .set_on("MultitapPort2", slots == 8);

    for number in 1..=8 {
        ini.remove_section(format!("Pad{number}").as_bytes());
    }
    for (pad, player) in pads.iter().zip(1..=slots) {
        // the pad 2 is on the second port: with one multitap, the next players are 3, 4 and 5
        let is_after = slots == 4 && player > 1;
        let name = format!("Pad{}", player + usize::from(is_after));
        let mut keys = section(ini, &name);
        for (option, value) in OPTIONS {
            keys.set(option, value);
        }
        for (control, binding) in BINDINGS {
            keys.set(control, format!("SDL-{}/{binding}", pad.index));
        }
    }
    write_hotkeys(launch, ini, FACES, ACTIONS, KEYBOARD);
}
