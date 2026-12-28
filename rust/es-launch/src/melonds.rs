// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.melonds), Copyright (c) 2026 The Batocera Team.

//! melonDS, for the Nintendo DS. It runs its own free BIOS, unless the three files of the real one are there. The
//! buttons of the first pad are given one by one.

use crate::config::section;
use crate::files::{parent, write};
use crate::gamepad::{Input, Kind};
use crate::launch::{bytes, Command, Error, Launch, CATALOG_OR_PACKAGE};
use crate::program;
use es_utils::ini::Ini;
use std::path::Path;
use std::{fs, io};

/// The names of melonDS and those of ES
const BUTTONS: [(&str, &str); 12] = [
    ("A", "a"),
    ("B", "b"),
    ("X", "x"),
    ("Y", "y"),
    ("Select", "select"),
    ("Start", "start"),
    ("Up", "up"),
    ("Down", "down"),
    ("Left", "left"),
    ("Right", "right"),
    ("L", "pageup"),
    ("R", "pagedown"),
];

const BIOS: [&str; 3] = ["bios7.bin", "bios9.bin", "firmware.bin"];

/// The number of an input for melonDS. It has none for an axis.
fn number(input: &Input) -> Option<i32> {
    let number = match input.kind {
        Kind::Button => input.id,
        Kind::Hat => 0x100 | (input.id << 4) | (input.value & 0xF),
        _ => return None,
    };
    (number >= 0).then_some(number)
}

fn configure(launch: &Launch, saves: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    let bios = |file: &str| launch.paths.bios.join(file);
    let has_bios = BIOS.iter().all(|file| bios(file).is_file());
    let saves_file = |name: &str| saves.join(name);

    section(ini, "")
        .set("MouseHide", "false")
        .set("MouseHideSeconds", "5")
        .set("PauseLostFocus", "false")
        .set_text("LastBIOSFolder", bytes(launch.paths.bios))
        .set_text("LastROMFolder", bytes(parent(launch.rom)))
        .set_on("LimitFPS", settings.is_on("melonds_framerate", true));
    section(ini, "DS")
        .set_text("BIOS7Path", bytes(&bios(BIOS[0])))
        .set_text("BIOS9Path", bytes(&bios(BIOS[1])))
        .set_text("FirmwarePath", bytes(&bios(BIOS[2])));
    section(ini, "DLDI")
        .set("Enable", "true")
        .set_text("FolderPath", bytes(saves))
        .set_text("ImagePath", bytes(&saves_file("dldi.bin")));
    section(ini, "DSi")
        .set("FullBIOSBoot", "false")
        .set_text("BIOS7Path", bytes(&bios("dsi_bios7.bin")))
        .set_text("BIOS9Path", bytes(&bios("dsi_bios9.bin")))
        .set_text("FirmwarePath", bytes(&bios("dsi_firmware.bin")))
        .set_text("NANDPath", bytes(&bios("dsi_nand.bin")));
    section(ini, "DSi.SD")
        .set("Enable", "true")
        .set_text("FolderPath", bytes(saves))
        .set_text("ImagePath", bytes(&saves_file("dsisd.bin")));
    section(ini, "Emu")
        .set("DirectBoot", "true")
        .set_on("ExternalBIOSEnable", has_bios)
        .set_number("ConsoleType", settings.number("melonds_console", 0)); // DS, DSi

    let renderer = settings.number("melonds_renderer", 0); // software, OpenGL, OpenGL compute
    section(ini, "3D").set_number("Renderer", renderer);
    let has_vsync = settings.is_on("melonds_vsync", false);
    let mut screen = section(ini, "Screen");
    screen
        .set_on("UseGL", renderer != 0)
        .set_on("VSync", has_vsync);
    if has_vsync {
        screen.set("VSyncInterval", "1");
    }
    let mut gl = section(ini, "3D.GL");
    gl.set("ScaleFactor", settings.text("melonds_resolution", "5"));
    if settings.get("melonds_resolution").is_some() {
        gl.set("HiresCoordinates", "true");
    }
    gl.set_on("BetterPolygons", settings.is_on("melonds_polygons", false));

    section(ini, "Instance0")
        .set_text("SaveFilePath", bytes(saves))
        .set_text("SavestatePath", bytes(saves))
        .set_text("CheatFilePath", bytes(&saves_file("cheats")))
        .set_on("EnableCheats", settings.is_on("melonds_cheats", false));
    let has_firmware = settings.is_on("melonds_use_fw_settings", false);
    section(ini, "Instance0.Firmware")
        .set_on("OverrideSettings", has_firmware)
        .set_number("Language", settings.number("melonds_language", 1))
        .set_number("BirthdayDay", settings.number("melonds_day", 1))
        .set_number("BirthdayMonth", settings.number("melonds_month", 1));
    configure_windows(launch, ini);
    configure_pad(launch, ini);
}

/// One window, or one for each screen
fn configure_windows(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    let is_scaled = settings.is_on("melonds_scaling", false);
    let is_dual = settings.is_on("melonds_dual_screen", false);
    let number = |key, dual| {
        if is_dual {
            dual
        } else {
            settings.number(key, 0)
        }
    };
    let is_swapped = !is_dual && settings.is_on("melonds_screenswap", false);
    section(ini, "Instance0.Window0")
        .set_on("ShowOSD", settings.is_on("melonds_osd", false))
        .set_on("IntegerScaling", is_scaled)
        .set_number("ScreenRotation", number("melonds_rotation", 0))
        .set_on("ScreenSwap", is_swapped)
        .set_number("ScreenLayout", number("melonds_layout", 0))
        .set_number("ScreenSizing", number("melonds_screensizing", 4));
    section(ini, "Instance0.Window1")
        .set_on("Enabled", is_dual)
        .set("ScreenRotation", "0")
        .set("ScreenSwap", "false")
        .set("ScreenLayout", "0")
        .set("ScreenSizing", "5")
        .set_on("IntegerScaling", is_scaled);
}

fn configure_pad(launch: &Launch, ini: &mut Ini) {
    ini.remove_section(b"Instance0.Joystick");
    let Some(pad) = launch.first_pad() else {
        return;
    };
    section(ini, "Instance0").set_number("JoystickID", pad.index.max(0));
    let mut joystick = section(ini, "Instance0.Joystick");
    for (button, name) in BUTTONS {
        if let Some(number) = pad.input(name).and_then(number) {
            joystick.set_number(button, number);
        }
    }
}

fn write_files(launch: &Launch, saves: &Path, file: &Path) -> io::Result<()> {
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    configure(launch, saves, &mut ini);
    fs::create_dir_all(saves.join("cheats"))?;
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let home = &launch.paths.configs.join("melonds");
    let saves = &launch.paths.saves.join("nds");
    let shared = [home, saves, launch.paths.bios, parent(launch.rom)];
    let mut command = program::command(launch, "melonds", &["melonDS", "melonds"], &shared)
        .ok_or_else(|| Error::missing("melonDS", CATALOG_OR_PACKAGE))?;
    let settings = program::settings_folder(&command, home.join("melonDS"), "portable");
    write_files(launch, saves, &settings.join("melonDS.toml"))
        .map_err(|error| Error::cannot_write("melonDS", &error))?;

    command.add([b"-f", bytes(launch.rom)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.set_variable("XDG_DATA_HOME", bytes(saves));
    command.is_closed_by_hotkey = true; // its hotkeys are on the keyboard
    Ok(command)
}
