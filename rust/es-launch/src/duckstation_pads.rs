// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

//! The pads of `DuckStation`.

use crate::config::section;
use crate::launch::Launch;
use crate::sdl_pads::write_hotkeys;
use es_utils::ini::Ini;

/// The controls of a `PlayStation` pad, with those of SDL
const BINDINGS: &[(&str, &str)] = &[
    ("Up", "DPadUp"),
    ("Right", "DPadRight"),
    ("Down", "DPadDown"),
    ("Left", "DPadLeft"),
    ("Triangle", "Y"),
    ("Circle", "B"),
    ("Cross", "A"),
    ("Square", "X"),
    ("Select", "Back"),
    ("Start", "Start"),
    ("L1", "LeftShoulder"),
    ("R1", "RightShoulder"),
    ("L2", "+LeftTrigger"),
    ("R2", "+RightTrigger"),
    ("L3", "LeftStick"),
    ("R3", "RightStick"),
    ("LLeft", "-LeftX"),
    ("LRight", "+LeftX"),
    ("LDown", "+LeftY"),
    ("LUp", "-LeftY"),
    ("RLeft", "-RightX"),
    ("RRight", "+RightX"),
    ("RDown", "+RightY"),
    ("RUp", "-RightY"),
    ("SmallMotor", "SmallMotor"),
    ("LargeMotor", "LargeMotor"),
];

/// Those that a `neGcon` has in place of them
const NEGCON: &[(&str, &str)] = &[
    ("A", "B"),
    ("B", "Y"),
    ("I", "+RightTrigger"),
    ("II", "+LeftTrigger"),
    ("L", "LeftShoulder"),
    ("R", "RightShoulder"),
    ("SteeringLeft", "-LeftX"),
    ("SteeringRight", "+LeftX"),
];

const FACES: [&str; 4] = ["A", "B", "X", "Y"];

/// In the order of `HOTKEYS`
const ACTIONS: [&str; 10] = [
    "PowerOff",
    "OpenPauseMenu",
    "Reset",
    "LoadSelectedSaveState",
    "SaveSelectedSaveState",
    "SelectNextSaveStateSlot",
    "SelectPreviousSaveStateSlot",
    "Rewind",
    "FastForward",
    "Screenshot",
];

const KEYBOARD: &[(&str, &str)] = &[
    ("FastForward", "Keyboard/Tab"),
    ("Reset", "Keyboard/F6"),
    ("LoadSelectedSaveState", "Keyboard/F1"),
    ("SaveSelectedSaveState", "Keyboard/F2"),
    ("SelectPreviousSaveStateSlot", "Keyboard/F3"),
    ("SelectNextSaveStateSlot", "Keyboard/F4"),
    ("Screenshot", "Keyboard/F10"),
    ("Rewind", "Keyboard/F5"),
    ("OpenPauseMenu", "Keyboard/F7"),
    ("ChangeDisc", "Keyboard/F8"),
    ("PowerOff", "Keyboard/Escape"),
];

pub fn configure(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    for number in 1..=8 {
        let name = format!("Pad{number}");
        ini.remove_section(name.as_bytes());
        section(ini, &name).set("Type", "None");
    }
    let multitap = match launch.pads.len() {
        0..=2 => "Disabled",
        3..=4 => "Port1Only",
        _ => "BothPorts",
    };
    section(ini, "ControllerPorts")
        .set("ControllerSettingsMigrated", "true")
        .set("MultitapMode", multitap)
        .set("PointerXScale", "8")
        .set("PointerYScale", "8")
        .set("PointerXInvert", "false")
        .set("PointerYInvert", "false");

    let digital_mode = settings.text("duckstation_digitalmode", "false");
    for (pad, player) in launch.pads.iter().zip(1..=8) {
        const USUAL: &str = "DigitalController";
        let kind = match player {
            1 => settings.text("duckstation_Controller1", USUAL),
            2 => settings.text("duckstation_Controller2", USUAL),
            _ => USUAL.as_bytes(),
        };
        let name = format!("Pad{player}");
        let mut keys = section(ini, &name);
        let control = |control: &str| format!("SDL-{}/{control}", pad.index);
        keys.set("Type", kind);
        for (option, binding) in BINDINGS {
            keys.set(option, control(binding));
        }
        keys.set("VibrationBias", "8")
            .set("AnalogDPadInDigitalMode", digital_mode);
        match kind {
            b"AnalogController" if digital_mode != b"false" => {
                keys.set("Analog", control("Guide"));
            }
            b"NeGcon" | b"NeGconRumble" => {
                for (option, binding) in NEGCON {
                    keys.set(option, control(binding));
                }
            }
            b"PlayStationMouse" => {
                keys.set("Right", control("B")).set("Left", control("A"));
            }
            _ => {}
        }
    }
    write_hotkeys(launch, ini, FACES, ACTIONS, KEYBOARD);
}
