// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.hatari), Copyright (c) 2026 The Batocera Team.

//! Hatari, for the Atari ST and its successors. It needs the system of the machine, a TOS: `tos104fr.img`, or the free
//! `EmuTOS`, such as `etos256us.img`. A `.hd` file is a hard disk, a `.gemdos` one a folder used as a hard disk, and the
//! other ones are floppies.

use crate::config::section;
use crate::files::{parent, split_name, write};
use crate::gamepad::Kind;
use crate::launch::{bytes, path, Command, Error, Launch, Reason};
use crate::program;
use es_utils::ini::Ini;
use std::fs::{self, File};
use std::path::{Path, PathBuf};

struct Machine {
    /// In the options of ES
    option: &'static [u8],
    name: &'static str,
    /// The versions of its TOS, the best first
    versions: &'static [&'static str],
}

const MACHINES: [Machine; 5] = [
    Machine {
        option: b"520st",
        name: "st",
        versions: &["etos256", "104", "102", "100"],
    },
    Machine {
        option: b"1040ste",
        name: "ste",
        versions: &["etos256", "162", "106"],
    },
    Machine {
        option: b"megaste",
        name: "megaste",
        versions: &["etos256", "206", "205"],
    },
    Machine {
        option: b"tt",
        name: "tt",
        versions: &["etos512", "306"],
    },
    Machine {
        option: b"falcon",
        name: "falcon",
        versions: &["etos512", "404", "402", "400"],
    },
];

const LANGUAGES: [&str; 10] = ["us", "uk", "de", "es", "fr", "it", "nl", "ru", "se", ""];

/// The options of the player that are given as they are
const OPTIONS: [(&str, &str); 4] = [
    ("--cpuclock", "hatari_cpu_clock"),
    ("--frameskips", "hatari_frameskip"),
    ("--monitor", "hatari_monitor"),
    ("--sound", "hatari_sound"),
];

/// "`1040ste_162`" is a machine and the version of its TOS, or "auto". An unknown one is the first machine.
fn machine(option: &[u8]) -> (&'static Machine, Option<&'static str>) {
    let known = option.iter().position(|c| *c == b'_').and_then(|end| {
        let machine = MACHINES.iter().find(|m| m.option == &option[..end])?;
        let version = &option[end + 1..];
        let mut versions = machine.versions.iter();
        let found = versions.find(|known| known.as_bytes() == version);
        (found.is_some() || version == b"auto").then_some((machine, found.copied()))
    });
    known.unwrap_or((&MACHINES[0], None))
}

/// The version and the language that the player wants, then the other ones
fn find_tos(
    bios: &Path,
    machine: &Machine,
    version: Option<&str>,
    language: &[u8],
) -> Option<PathBuf> {
    let languages = LANGUAGES.map(str::as_bytes);
    let versions = version.iter().chain(machine.versions);
    let mut names = versions.flat_map(|version| {
        let start = if version.starts_with("etos") {
            ""
        } else {
            "tos"
        };
        let languages = std::iter::once(language).chain(languages);
        languages
            .map(move |language| [start.as_bytes(), version.as_bytes(), language, b".img"].concat())
    });
    names.find_map(|name| Some(bios.join(path(&name))).filter(|file| file.exists()))
}

fn configure(launch: &Launch, ini: &mut Ini) {
    // only the pads of ES
    for number in 0..=5 {
        let name = format!("Joystick{number}");
        if ini.has_section(name.as_bytes()) {
            section(ini, &name)
                .set("nJoyId", "-1")
                .set("nJoystickMode", "0");
        }
    }
    for pad in launch
        .pads
        .iter()
        .filter(|pad| (1..=5).contains(&pad.player))
    {
        let name = format!("Joystick{}", pad.player);
        let mut joystick = section(ini, &name);
        joystick
            .set_number("nJoyId", pad.index.max(0))
            .set("nJoystickMode", "1");
        for (number, button) in (0..).zip(["y", "b", "a"]) {
            let input = pad.input(button);
            let input = input.filter(|input| input.kind == Kind::Button);
            let id = input.map_or(number, |input| input.id);
            joystick.set_number(&format!("nJoyBut{}Index", number + 1), id);
        }
    }
    section(ini, "Log").set("bConfirmQuit", "FALSE");
    let settings = &launch.settings;
    let has_bar = match settings.get("hatari_statusbar") {
        Some(_) => settings.is_on("hatari_statusbar", false),
        None => settings.is_on("showFPS", false),
    };
    let has_bar = if has_bar { "TRUE" } else { "FALSE" };
    section(ini, "Screen").set("bShowStatusbar", has_bar);
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let settings = &launch.settings;
    let bios = launch.paths.bios;
    let home = &launch.paths.configs.join("hatari");
    let shared = [home, bios, parent(launch.rom)];
    let mut command = program::command(launch, "hatari", &["hatari"], &shared)
        .ok_or_else(|| Error::missing("Hatari", "with your package manager (hatari)"))?;

    let (machine, version) = machine(settings.text("model", "520st_auto"));
    let language = settings.text("language", "us");
    let tos = find_tos(bios, machine, version, language).ok_or_else(|| {
        let message = [
            b"No TOS for the Atari ",
            machine.name.as_bytes(),
            b" in ",
            bytes(bios),
            b": put one there, such as tos104us.img or EmuTOS (etos256us.img).",
        ];
        Error::new(Reason::Other, message.concat())
    })?;

    let file = &home.join("hatari.cfg");
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    configure(launch, &mut ini);
    write(file, &ini.to_text()).map_err(|error| Error::cannot_write("Hatari", &error))?;

    let memory = settings.number("ram", 0).clamp(0, 14).to_string();
    command.add([b"--configfile", bytes(file), b"--fullscreen"]);
    command.add(["--machine", machine.name]);
    command.add([b"--tos", bytes(&tos), b"--memsize", memory.as_bytes()]);
    for (option, key) in OPTIONS {
        if let Some(value) = settings.get(key) {
            command.add([option.as_bytes(), value]);
        }
    }
    if settings.is_on("hatari_fast_forward", false) {
        command.add(["--fast-forward", "true"]);
    }
    match &split_name(launch.rom).1.to_ascii_lowercase()[..] {
        b".hd" => {
            let is_acsi = settings.get("hatari_drive") == Some(b"ACSI");
            command.add([if is_acsi { "--acsi" } else { "--ide-master" }]);
            command.add([bytes(launch.rom)]);
        }
        b".gemdos" => {
            // it wants a floppy too
            let blank = &home.join("blank.st");
            if !blank.exists() {
                let _ = File::create(blank);
            }
            command.add([b"--harddrive", bytes(launch.rom), bytes(blank)]);
        }
        _ => command.add([b"--disk-a", bytes(launch.rom), b"--drive-b", b"off"]),
    }
    command.is_closed_by_hotkey = true;
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_model_is_a_machine_and_a_version() {
        for (option, name, version) in [
            ("1040ste_162", "ste", Some("162")),
            ("falcon_404", "falcon", Some("404")),
            ("tt_auto", "tt", None),
            ("falcon_999", "st", None),
            ("amiga_auto", "st", None),
            ("520st", "st", None),
        ] {
            let (machine, found) = machine(option.as_bytes());
            assert_eq!((machine.name, found), (name, version), "{option}");
        }
    }
}
