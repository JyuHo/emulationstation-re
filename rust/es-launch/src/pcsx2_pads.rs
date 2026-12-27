// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-pcsx2, Copyright (c) 2026 The Batocera Team.

//! The pads of `PCSX2`.

use crate::config::section;
use crate::launch::Launch;
use crate::sdl_pads::write_hotkeys;
use crate::sony;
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

const BRAKE: &str = "+LeftTrigger";
const ACCELERATE: &str = "+RightTrigger";

/// The controls that the triggers take in a racing game, instead of L2 and R2: the brake, then the accelerator
fn driving(option: &[u8]) -> Option<[&'static str; 2]> {
    match option {
        b"square_cross" => Some(["Square", "Cross"]),
        b"righty" => Some(["RDown", "RUp"]),
        b"lefty" => Some(["LDown", "LUp"]),
        _ => None,
    }
}

/// The controls of the `DualShock` 2 with those of SDL. Square and cross keep their buttons too, for the menus of the
/// game. A stick leaves its axis to the triggers: when it shakes a little, it would take the speed back.
fn bindings(driving: Option<[&'static str; 2]>) -> Vec<(&'static str, &'static str)> {
    let Some([brake, accelerate]) = driving else {
        return BINDINGS.to_vec();
    };
    let is_left_out = |control: &str, binding: &str| {
        let is_taken = control == brake || control == accelerate;
        matches!(control, "L2" | "R2") || (is_taken && binding.ends_with('Y'))
    };
    let mut all = BINDINGS.to_vec();
    all.retain(|(control, binding)| !is_left_out(control, binding));
    all.extend([(brake, BRAKE), (accelerate, ACCELERATE)]);
    all
}

pub fn configure(launch: &Launch, ini: &mut Ini) {
    let pads = &launch.pads;
    // a multitap on the first port for four players, on both for eight
    let multitap = launch.settings.text("pcsx2_multitap", "");
    let slots = match (multitap, pads.len()) {
        (b"8", 5..) => 8,
        (b"4" | b"8", 3..) => 4,
        _ => 2,
    };
    // SDL has a mode that is better for them
    let mut played = pads.iter().take(slots);
    let has_sony = played.any(|pad| sony::kind(pad.guid).is_some());
    section(ini, "InputSources")
        .set_on("Keyboard", true)
        .set_on("Mouse", true)
        .set_on("SDL", true)
        .set_on("SDLControllerEnhancedMode", has_sony);
    section(ini, "Pad")
        .set_on("MultitapPort1", slots >= 4)
        .set_on("MultitapPort2", slots == 8);

    let bindings = bindings(driving(launch.settings.text("pcsx2_triggersdriving", "")));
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
        for (control, binding) in &bindings {
            keys.add(control, format!("SDL-{}/{binding}", pad.index));
        }
    }
    write_hotkeys(launch, ini, FACES, ACTIONS, KEYBOARD);
}

#[cfg(test)]
mod tests {
    use super::*;

    /// What a control answers to
    fn of(option: &str, control: &str) -> Vec<&'static str> {
        let all = bindings(driving(option.as_bytes())).into_iter();
        all.filter(|(name, _)| *name == control)
            .map(|(_, binding)| binding)
            .collect()
    }

    #[test]
    fn the_usual_controls_do_not_change() {
        assert_eq!(bindings(driving(b"")), BINDINGS);
        assert_eq!(bindings(driving(b"unknown")), BINDINGS);
    }

    #[test]
    fn square_and_cross_keep_their_buttons() {
        assert_eq!(of("square_cross", "Square"), ["FaceWest", "+LeftTrigger"]);
        assert_eq!(of("square_cross", "Cross"), ["FaceSouth", "+RightTrigger"]);
        assert_eq!(of("square_cross", "LUp"), ["-LeftY"]);
    }

    #[test]
    fn a_stick_leaves_its_axis_to_the_triggers() {
        for (option, down, up, side) in [
            ("righty", "RDown", "RUp", "RLeft"),
            ("lefty", "LDown", "LUp", "LLeft"),
        ] {
            assert_eq!(of(option, down), ["+LeftTrigger"]);
            assert_eq!(of(option, up), ["+RightTrigger"]);
            assert_eq!(of(option, side).len(), 1);
            assert_eq!(of(option, "Cross"), ["FaceSouth"]);
        }
    }

    #[test]
    fn the_triggers_have_a_single_use() {
        for option in ["square_cross", "righty", "lefty"] {
            assert!(of(option, "L2").is_empty() && of(option, "R2").is_empty());
        }
    }
}
