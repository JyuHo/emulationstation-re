// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.vice), Copyright (c) 2026 The Batocera Team.

//! VICE, for the computers of Commodore. It has a program for each machine: that of the core, else that of the system.
//!
//! The first player has the port 2, that most games read, and the second one the port 1. The VIC-20 only has the port 1.
//! An option `vice.<section>.<resource>` of ES sets any resource of the configuration.

use crate::config::{section, set_keys};
use crate::files::{name, parent, write};
use crate::gamepad::{Input, Kind};
use crate::launch::{bytes, path, Command, Error, Launch};
use crate::program;
use es_utils::ini::Ini;
use std::path::Path;
use std::{fs, io};

struct Machine {
    program: &'static str,
    section: &'static str,
    /// The names of its video chips, in the resources
    chips: &'static [&'static str],
}

const fn machine(
    program: &'static str,
    section: &'static str,
    chips: &'static [&'static str],
) -> Machine {
    Machine {
        program,
        section,
        chips,
    }
}

/// The first one is for the systems that are not in `SYSTEMS`
const MACHINES: [Machine; 8] = [
    machine("x64sc", "C64SC", &["VICII"]),
    machine("x64", "C64", &["VICII"]),
    machine("x64dtv", "C64DTV", &["VICII"]),
    machine("xscpu64", "SCPU64", &["VICII"]),
    machine("x128", "C128", &["VICII", "VDC"]),
    machine("xvic", "VIC20", &["VIC"]),
    machine("xplus4", "PLUS4", &["TED"]),
    machine("xpet", "PET", &["Crtc"]),
];

const SYSTEMS: [(&[u8], &str); 6] = [
    (b"c128", "x128"),
    (b"c20", "xvic"),
    (b"vic20", "xvic"),
    (b"cplus4", "xplus4"),
    (b"plus4", "xplus4"),
    (b"pet", "xpet"),
];

/// The inputs of ES and the lines of a joystick: the directions, then three buttons
const LINES: [(&str, i32); 7] = [
    ("up", 1),
    ("down", 2),
    ("left", 4),
    ("right", 8),
    ("b", 16),
    ("a", 32),
    ("y", 64),
];

/// The devices before are the keyboard
const FIRST_JOYSTICK: i32 = 4;

fn find_machine(launch: &Launch) -> &'static Machine {
    let find = |name: &[u8]| MACHINES.iter().find(|m| m.program.as_bytes() == name);
    let system = SYSTEMS.iter().find(|(name, _)| *name == launch.system_name);
    let of_system = || find(system?.1.as_bytes());
    let machine = find(launch.core).or_else(of_system);
    machine.unwrap_or(&MACHINES[0])
}

/// The type of an input for VICE and its number: 0 for the axes, 1 for the buttons and 2 for the hats
fn source(input: &Input) -> Option<(i32, i32)> {
    match input.kind {
        Kind::Button => Some((1, input.id)),
        Kind::Axis => Some((0, input.id * 2 + i32::from(input.value < 0))),
        Kind::Hat => {
            let direction = [1, 4, 8, 2].iter().position(|v| *v == input.value)?;
            Some((2, input.id * 4 + direction as i32))
        }
        Kind::Key => None,
    }
}

/// The file that says what each input of the pads does
fn joystick_map(launch: &Launch) -> Vec<u8> {
    let mut out = b"# Written by ES at each launch\n\n!CLEAR\n".to_vec();
    for pad in &launch.pads {
        out.extend([b"\n# ", pad.name, b"\n"].concat());
        let source = |name| pad.input(name).and_then(source);
        let index = pad.index.max(0);
        for (name, line) in LINES {
            if let Some((kind, number)) = source(name) {
                out.extend(format!("{index} {kind} {number} 1 {line}\n").bytes());
            }
        }
        if let Some((kind, number)) = source("select") {
            out.extend(format!("{index} {kind} {number} 4\n").bytes()); // the menu of VICE
        }
    }
    out
}

fn configure(launch: &Launch, machine: &Machine, map: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    let mut resources = section(ini, machine.section);
    resources.set("SaveResourcesOnExit", "0");
    let has_border = !settings.is_on("noborder", false);
    for chip in machine.chips {
        resources
            .set(&format!("{chip}Fullscreen"), "1")
            .set(&format!("{chip}FullscreenMode"), "0") // the resolution of the desktop
            .set(
                &format!("{chip}AspectMode"),
                if has_border { "2" } else { "0" },
            );
        if !matches!(*chip, "VDC" | "Crtc") {
            let mode = if has_border { "0" } else { "3" };
            resources.set(&format!("{chip}BorderMode"), mode);
        }
    }
    resources.set("JoyPort1Device", "1"); // a joystick

    if let Some(model) = settings.get("vice_sid_model") {
        resources.set("SidModel", model);
    }
    if let Some(drive) = settings.get("vice_drive_type") {
        resources.set("Drive8Type", drive);
    }
    if settings.get("vice_true_drive").is_some() {
        let is_true = settings.is_on("vice_true_drive", false);
        resources.set("Drive8TrueEmulation", if is_true { "1" } else { "0" });
    }
    if let Some(filter) = settings.get("vice_video_filter") {
        resources.set(&format!("{}Filter", machine.chips[0]), filter);
    }

    let device = |player: usize| {
        let pad = launch.pads.get(player);
        pad.map_or(0, |pad| FIRST_JOYSTICK + pad.index.max(0))
    };
    if machine.section == "VIC20" {
        resources.set_number("JoyDevice1", device(0));
    } else {
        let is_swapped = settings.is_on("vice_swap_joysticks", false);
        let (first, second) = if is_swapped { (0, 1) } else { (1, 0) };
        resources.set_number("JoyDevice1", device(first));
        resources.set_number("JoyDevice2", device(second));
    }
    resources.set("JoyMapFile", bytes(map));
    set_keys(ini, settings, "vice.");
}

fn write_files(launch: &Launch, machine: &Machine, file: &Path, map: &Path) -> io::Result<()> {
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    ini.set_separator(b"=");
    configure(launch, machine, map, &mut ini);
    write(file, &ini.to_text())?;
    write(map, &joystick_map(launch))
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let home = &launch.paths.configs.join("vice");
    let machine = find_machine(launch);
    let shared = [home, launch.paths.bios, parent(launch.rom)];
    let source = "from the emulator catalog or your package manager (vice)";
    let mut command = program::command(launch, "vice", &[machine.program], &shared)
        .ok_or_else(|| Error::missing("VICE", source))?;
    let (file, map) = (&home.join("vicerc"), &home.join("joymap.vjm"));
    write_files(launch, machine, file, map).map_err(|error| Error::cannot_write("VICE", &error))?;

    // the Flatpak starts x64sc: the other machines are its other commands
    if name(path(&command.arguments[0])) == b"flatpak" {
        let option = format!("--command={}", machine.program);
        let application = command.arguments.len() - 1;
        command.arguments.insert(application, option.into());
    }
    command.add([b"-config", bytes(file), bytes(launch.rom)]);
    command.is_closed_by_hotkey = true;
    Ok(command)
}
