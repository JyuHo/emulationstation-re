// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.ymir), Copyright (c) 2026 The Batocera Team.

//! Ymir, for the Saturn. It makes a pad of each kind of controller of the console, and the option of ES gives the one
//! that is plugged. The keys of its own keyboard layout stay.

use crate::config::{load, section};
use crate::files::{parent, write};
use crate::launch::{bytes, Command, Error, Launch, Pad};
use crate::program;
use es_utils::ini::Ini;
use es_utils::numbers::leading_double;
use std::path::{Path, PathBuf};
use std::{fs, io};

/// The controls of the console, each with one or several inputs
type Binds = &'static [(&'static str, &'static str)];

struct Peripheral {
    name: &'static str,
    pad: Binds,
    /// For each player
    keyboard: [Binds; 2],
    /// The keys that change the mode of the controller
    switch: [&'static str; 2],
}

const KEYBOARD_1: Binds = &[
    ("A", "J"),
    ("B", "K"),
    ("C", "L"),
    ("X", "U"),
    ("Y", "I"),
    ("Z", "O"),
    ("L", "Q"),
    ("R", "E"),
    ("Up", "W"),
    ("Down", "S"),
    ("Left", "A"),
    ("Right", "D"),
    ("Start", "F G H"),
];

const KEYBOARD_2: Binds = &[
    ("A", "KeyPad1"),
    ("B", "KeyPad2"),
    ("C", "KeyPad3"),
    ("X", "KeyPad4"),
    ("Y", "KeyPad5"),
    ("Z", "KeyPad6"),
    ("L", "Insert KeyPad7"),
    ("R", "PageUp KeyPad9"),
    ("Up", "Home Up"),
    ("Down", "End Down"),
    ("Left", "Delete Left"),
    ("Right", "PageDown Right"),
    ("Start", "KeyPadEnter"),
];

const PERIPHERALS: [Peripheral; 4] = [
    Peripheral {
        name: "AnalogPad",
        pad: &[
            ("A", "GamepadX"),
            ("B", "GamepadA"),
            ("C", "GamepadB"),
            ("X", "GamepadLeftBumper"),
            ("Y", "GamepadY"),
            ("Z", "GamepadRightBumper"),
            ("Start", "GamepadStart"),
            ("SwitchMode", "GamepadLeftThumb"),
            ("DPad", "GamepadDPad"),
            ("AnalogStick", "GamepadLeftStick"),
            ("AnalogL", "GamepadLeftTrigger"),
            ("AnalogR", "GamepadRightTrigger"),
        ],
        keyboard: [KEYBOARD_1, KEYBOARD_2],
        switch: ["Ctrl+B", "KeyPadAdd"],
    },
    Peripheral {
        name: "ControlPad",
        pad: &[
            ("A", "GamepadX"),
            ("B", "GamepadA"),
            ("C", "GamepadB"),
            ("X", "GamepadLeftBumper"),
            ("Y", "GamepadY"),
            ("Z", "GamepadRightBumper"),
            ("L", "GamepadLeftTriggerButton"),
            ("R", "GamepadRightTriggerButton"),
            ("Start", "GamepadStart"),
            ("DPad", "GamepadLeftStick GamepadDPad"),
        ],
        keyboard: [KEYBOARD_1, KEYBOARD_2],
        switch: ["", ""],
    },
    Peripheral {
        name: "ArcadeRacer",
        pad: &[
            ("A", "GamepadX"),
            ("B", "GamepadA"),
            ("C", "GamepadB"),
            ("X", "GamepadLeftBumper"),
            ("Y", "GamepadY"),
            ("Z", "GamepadRightBumper"),
            ("Start", "GamepadStart"),
            ("Up", "GamepadDpadDown GamepadRightTriggerButton"),
            ("Down", "GamepadDpadUp GamepadLeftTriggerButton"),
            ("Wheel", "GamepadLeftStickX"),
        ],
        keyboard: [
            &[
                ("A", "J"),
                ("B", "K"),
                ("C", "L"),
                ("X", "U"),
                ("Y", "I"),
                ("Z", "O"),
                ("Start", "F G H"),
                ("Up", "S"),
                ("Down", "W"),
                ("WheelLeft", "A"),
                ("WheelRight", "D"),
            ],
            &[
                ("A", "KeyPad1"),
                ("B", "KeyPad2"),
                ("C", "KeyPad3"),
                ("X", "KeyPad4"),
                ("Y", "KeyPad5"),
                ("Z", "KeyPad6"),
                ("Start", "KeyPadEnter"),
                ("Up", "Down End"),
                ("Down", "Up Home"),
                ("WheelLeft", "Delete Left"),
                ("WheelRight", "PageDown Right"),
            ],
        ],
        switch: ["", ""],
    },
    Peripheral {
        name: "MissionStick",
        pad: &[
            ("A", "GamepadX"),
            ("B", "GamepadA"),
            ("C", "GamepadB"),
            ("X", "GamepadLeftBumper"),
            ("Y", "GamepadY"),
            ("Z", "GamepadRightBumper"),
            ("L", "GamepadLeftThumb"),
            ("R", "GamepadRightThumb"),
            ("Start", "GamepadStart"),
            ("SwitchMode", "GamepadBack"),
            ("MainStick", "GamepadLeftStick GamepadDPad"),
            ("MainThrottle", "GamepadLeftTrigger"),
            ("SubStick", "GamepadRightStick"),
            ("SubThrottle", "GamepadRightTrigger"),
        ],
        keyboard: [
            &[
                ("A", "X"),
                ("B", "C"),
                ("C", "V"),
                ("X", "B"),
                ("Y", "N"),
                ("Z", "M"),
                ("L", "Q"),
                ("R", "E"),
                ("Start", "G"),
                ("SwitchMode", "Ctrl+B"),
                ("MainUp", "W"),
                ("MainDown", "S"),
                ("MainLeft", "A"),
                ("MainRight", "D"),
                ("MainThrottleUp", "R"),
                ("MainThrottleDown", "F"),
                ("MainThrottleMax", "Shift+R"),
                ("MainThrottleMin", "Shift+F"),
                ("SubUp", "I"),
                ("SubDown", "K"),
                ("SubLeft", "J"),
                ("SubRight", "L"),
                ("SubThrottleUp", "Y"),
                ("SubThrottleDown", "H"),
                ("SubThrottleMax", "Shift+Y"),
                ("SubThrottleMin", "Shift+H"),
            ],
            &[],
        ],
        switch: ["", ""],
    },
];

const OPTIONS: [&str; 2] = ["ymir_peripheral_p1", "ymir_peripheral_p2"];

/// "1.7777" becomes "16:9": the closest fraction, with a denominator up to 100
fn aspect(text: &[u8]) -> String {
    const USUAL: f64 = 4.0 / 3.0;
    let (value, length) = leading_double(text);
    let is_right = length > 0 && value.is_finite() && value > 0.0;
    let ratio = if is_right { value } else { USUAL };

    let mut best = (4, 3);
    let mut best_error = (ratio - USUAL).abs();
    for denominator in 1..=100 {
        let numerator = (ratio * f64::from(denominator)).round() as i32;
        let error = (ratio - f64::from(numerator) / f64::from(denominator)).abs();
        if numerator > 0 && error < best_error - 1e-12 {
            best = (numerator, denominator);
            best_error = error;
        }
    }
    format!("{}:{}", best.0, best.1)
}

/// A folder whose name ends with "/"
fn folder(path: &Path) -> Vec<u8> {
    [bytes(path), b"/"].concat()
}

fn configure_pad(launch: &Launch, ini: &mut Ini, pad: &Pad, number: usize) {
    let port = format!("Input.Port{}", number + 1);
    let kind = launch.settings.text(OPTIONS[number], "ControlPad");
    section(ini, &port).set_text("PeripheralType", kind);
    if !pad.device.is_empty() {
        section(ini, &port).set_text("DevicePath", pad.device);
    }
    let index = pad.index.max(0);
    for peripheral in &PERIPHERALS {
        let name = format!("{port}.{}", peripheral.name);
        if peripheral.name == "ArcadeRacer" {
            section(ini, &name).set("Sensitivity", "0.5");
        }
        // the keys first, as in the file that Ymir writes
        let mut controls: Vec<(&str, Vec<String>)> = Vec::new();
        let mut add = |control, inputs: &str, suffix: &str| {
            let inputs = inputs.split_whitespace();
            let inputs = inputs.map(|input| format!("\"{input}{suffix}\""));
            match controls.iter_mut().find(|(name, _)| *name == control) {
                Some((_, all)) => all.extend(inputs),
                None => controls.push((control, inputs.collect())),
            }
        };
        for (control, keys) in peripheral.keyboard[number] {
            add(control, keys, "");
        }
        if !peripheral.switch[number].is_empty() {
            add("SwitchMode", peripheral.switch[number], "");
        }
        for (control, inputs) in peripheral.pad {
            add(control, inputs, &format!("@{index}"));
        }
        let name = format!("{name}.Binds");
        let mut section = section(ini, &name);
        for (control, inputs) in controls {
            section.set(control, format!("[ {} ]", inputs.join(", ")));
        }
    }
}

fn configure(launch: &Launch, home: &Path, saves: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    let roms = parent(launch.rom);
    section(ini, "").set("ConfigVersion", "6"); // that of these keys
    section(ini, "General")
        .set_on("CheckForUpdates", false)
        .set_on("IncludeNightlyBuilds", false)
        .set_on("EnableDiscordPresence", false)
        .set_on("PauseWhenUnfocused", false);
    section(ini, "General.PathOverrides")
        .set_text("BackupMemory", bytes(&saves.join("backup")))
        .set_text("CDBlockROMImages", folder(&roms.join("cdb")))
        .set_text("Dumps", bytes(&saves.join("dumps")))
        .set_text("ExportedBackups", bytes(&saves.join("backup/exported")))
        .set_text("IPLROMImages", bytes(launch.paths.bios))
        .set_text("PersistentState", folder(&home.join("state")))
        .set_text("ROMCartImages", bytes(roms))
        .set_text("SaveStates", bytes(saves))
        .set_text("Screenshots", bytes(&screenshots(launch)));
    let is_per_game = settings.is_on("ymir_backup_ram_per_game", false);
    section(ini, "System")
        .set_on("AutoDetectRegion", true)
        .set_on("InternalBackupRAMPerGame", is_per_game);
    section(ini, "Cartridge").set_on("AutoLoadGameCarts", true);
    section(ini, "Video")
        .set_on("AutoResizeWindow", false)
        .set_on("DisplayVideoOutputInWindow", false)
        .set_on("FullScreen", true)
        .set_on("ForceAspectRatio", true)
        .set_on(
            "ForceIntegerScaling",
            settings.is_on("ymir_integer_scaling", false),
        )
        .set_text("ForcedAspect", aspect(settings.text("ymir_aspect", "")))
        .set_text("Rotation", settings.text("ymir_rotation", "Normal"));
    section(ini, "Video.SoftwareRenderer")
        .set_on("ThreadedVDP1", true)
        .set_on("ThreadedVDP2", true)
        .set_on("ThreadedDeinterlacer", true);
    section(ini, "Video.Enhancements")
        .set_on("Deinterlace", settings.is_on("ymir_interlace", true))
        .set_on("TransparentMeshes", settings.is_on("ymir_meshes", false));
    section(ini, "Input.Gamepad")
        .set("AnalogToDigitalSensitivity", "0.20000000298023224")
        .set("LSDeadzone", "0.15000000596046448")
        .set("RSDeadzone", "0.15000000596046448");

    // The pads change from one game to the next: nothing of the old ones stays
    for port in ["Input.Port1", "Input.Port2"] {
        for peripheral in &PERIPHERALS {
            let name = format!("{port}.{}", peripheral.name);
            ini.remove_section(format!("{name}.Binds").as_bytes());
            ini.remove_section(name.as_bytes());
        }
        ini.remove_section(port.as_bytes());
        section(ini, port).set_text("PeripheralType", "None");
    }
    for pad in &launch.pads {
        match pad.player {
            1 => configure_pad(launch, ini, pad, 0),
            2 => configure_pad(launch, ini, pad, 1),
            _ => {}
        }
    }
}

fn screenshots(launch: &Launch) -> PathBuf {
    launch.paths.screenshots.join("ymir")
}

fn write_files(launch: &Launch, home: &Path, saves: &Path) -> io::Result<()> {
    let file = &home.join("Ymir.toml");
    let mut ini = load(file);
    configure(launch, home, saves, &mut ini);
    for folder in [
        saves.join("backup/exported"),
        saves.join("dumps"),
        screenshots(launch),
        home.join("state"),
    ] {
        fs::create_dir_all(folder)?;
    }
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("ymir");
    let saves = &paths.saves.join("saturn/ymir");
    let shared = [
        home,
        saves,
        paths.bios,
        paths.screenshots,
        parent(launch.rom),
    ];
    let source = "from its releases (github.com/StrikerX3/Ymir) or with your package manager";
    let mut command = program::command(launch, "ymir", &["ymir", "ymir-sdl3"], &shared)
        .ok_or_else(|| Error::missing("Ymir", source))?;
    write_files(launch, home, saves).map_err(|error| Error::cannot_write("Ymir", &error))?;

    command.add([b"-p", bytes(home), bytes(launch.rom)]);
    command.is_closed_by_hotkey = true; // its hotkeys are on the keyboard
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_ratio_is_a_small_fraction() {
        for (text, expected) in [
            ("1.7777777", "16:9"),
            ("", "4:3"),
            ("nonsense", "4:3"),
            ("inf", "4:3"),
            ("-2", "4:3"),
            ("2.0", "2:1"),
        ] {
            assert_eq!(aspect(text.as_bytes()), expected, "{text}");
        }
    }
}
