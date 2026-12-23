// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.openmsx), Copyright (c) 2026 The Batocera Team.

//! openMSX, for the MSX, the `ColecoVision` and the Spectravideo. It keeps its own settings: ES gives it a script with the
//! pads, the folders and what the player chose.
//!
//! What a game is comes from its extension, or from that of the first file it knows in a `.zip`. A `.openmsx` file
//! has the names of two cartridges or two disks.

use crate::files::{parent, split_name, write};
use crate::gamepad::Kind;
use crate::launch::{bytes, path, Command, Error, Launch, Pad, Reason};
use crate::program;
use es_utils::text::trim;
use es_utils::zip::Archive;
use std::path::{Path, PathBuf};
use std::{fs, io};

const MACHINES: [(&[u8], &str); 6] = [
    (b"msx1", "Boosted_MSX2_EN"),
    (b"msx2", "Boosted_MSX2_EN"),
    (b"msx2+", "Boosted_MSX2+_JP"),
    (b"msxturbor", "Boosted_MSXturboR_with_IDE"),
    (b"colecovision", "ColecoVision_SGM"),
    (b"spectravideo", "Spectravideo_SVI-328"),
];

/// The buttons, with what they do when they are pressed, then released
const BUTTONS: [(&str, &str, &str); 5] = [
    ("pagedown", "set fastforward on", "set fastforward off"),
    ("select", "toggle pause", ""),
    ("start", "main_menu_toggle", ""),
    ("l3", "toggle_osd_keyboard", ""),
    ("r3", "toggle console", ""),
];

/// F2 and F3 of the MSX: other keys on the Spectravideo
const MSX_BUTTONS: [(&str, &str, &str); 2] = [
    ("y", "keymatrixdown 6 0x40", "keymatrixup 6 0x40"),
    ("x", "keymatrixdown 6 0x80", "keymatrixup 6 0x80"),
];

/// A path for a script. There is no way to write braces between braces.
fn word(path: &Path) -> Vec<u8> {
    let text = bytes(path).iter().filter(|c| !matches!(c, b'{' | b'}'));
    let mut word = vec![b'{'];
    word.extend(text);
    word.push(b'}');
    word
}

fn extension(file: &Path) -> Vec<u8> {
    split_name(file).1.to_ascii_lowercase()
}

fn extension_in_archive(archive: &Path) -> Option<Vec<u8>> {
    let archive = Archive::open(archive).ok()?;
    let mut extensions = archive.entries().iter().map(|e| extension(path(&e.name)));
    extensions.find(|extension| matches!(&extension[..], b".cas" | b".dsk" | b".ogv"))
}

/// The two files that a `.openmsx` file gives
fn pair(rom: &Path) -> Option<[PathBuf; 2]> {
    let list = fs::read(rom).unwrap_or_default();
    let names = list.split(|c| *c == b'\n').map(trim);
    let mut names = names.filter(|name| !name.is_empty());
    let mut next = || Some(parent(rom).join(path(names.next()?)));
    Some([next()?, next()?])
}

fn add_game(launch: &Launch, command: &mut Command) {
    let rom = launch.rom;
    let mut kind = extension(rom);
    if kind == b".zip" {
        kind = extension_in_archive(rom).unwrap_or(kind);
    }

    let mut machines = MACHINES.iter();
    let machine = machines.find(|(name, _)| *name == launch.system_name);
    let machine = match launch.settings.get("openmsx_machine") {
        Some(machine) => Some(machine),
        None if kind == b".ogv" => Some(&b"Pioneer_PX-7"[..]),
        None => machine.map(|(_, machine)| machine.as_bytes()),
    };
    if let Some(machine) = machine {
        command.add([b"-machine", machine]);
    }

    if let Some([first, second]) = pair(rom).filter(|_| kind == b".openmsx") {
        let options: [&[u8]; 2] = match &extension(&first)[..] {
            b".dsk" => [b"-diska", b"-diskb"],
            _ => [b"-carta", b"-cartb"],
        };
        command.add([options[0], bytes(&first), options[1], bytes(&second)]);
        return;
    }
    let is_hard_disk = launch.settings.get("openmsx_disk") == Some(b"hda");
    let option = match &kind[..] {
        b".ogv" => "-laserdisc",
        b".cas" => "-cassetteplayer",
        b".dsk" if is_hard_disk => "-hda",
        b".dsk" => "-diska",
        _ => "-cart",
    };
    command.add([option.as_bytes(), bytes(rom)]);
}

fn add_pad(launch: &Launch, pad: &Pad, port: char, out: &mut String) {
    let number = pad.index.max(0) + 1;
    *out += &format!("plug joyport{port} joystick{number}\n");
    for (direction, inputs) in [
        ("LEFT", "-axis0 L_hat0"),
        ("RIGHT", "+axis0 R_hat0"),
        ("UP", "-axis1 U_hat0"),
        ("DOWN", "+axis1 D_hat0"),
    ] {
        *out += &format!("dict set joystick{number}_config {direction} {{{inputs}}}\n");
    }
    let msx: &[_] = match launch.system_name {
        b"spectravideo" => &[],
        _ => &MSX_BUTTONS,
    };
    for (name, down, up) in msx.iter().chain(&BUTTONS) {
        let Some(input) = pad.input(name).filter(|i| i.kind == Kind::Button) else {
            continue;
        };
        for (event, action) in [("down", down), ("up", up)] {
            if !action.is_empty() {
                let id = input.id;
                *out += &format!("bind \"joy{number} button{id} {event}\" \"{action}\"\n");
            }
        }
    }
}

fn script(launch: &Launch) -> Vec<u8> {
    let settings = &launch.settings;
    let on = |is_on| if is_on { &b"on"[..] } else { b"off" };
    let mut out = Vec::new();
    let mut line = |pieces: &[&[u8]]| {
        out.extend(pieces.concat());
        out.push(b'\n');
    };
    let folder = |name: &str| word(&launch.paths.bios.join(name));

    line(&[b"# Written by ES at each launch"]);
    let system = folder("Machines");
    line(&[
        b"filepool add -path ",
        &system,
        b" -types system_rom -position 1",
    ]);
    if settings.get("openmsx_fullscreen").is_some() {
        let is_full = settings.is_on("openmsx_fullscreen", true);
        line(&[b"set fullscreen ", on(is_full)]);
    }
    if let Some(scale) = settings.get("openmsx_scale") {
        line(&[b"set scale_factor ", scale]);
    }
    if let Some(scanlines) = settings.get("openmsx_scanlines") {
        line(&[b"set scanline ", scanlines]);
    }
    let system = folder("openmsx");
    line(&[
        b"filepool add -path ",
        &system,
        b" -types system_rom -position 2",
    ]);
    let is_fast = settings.is_on("openmsx_loading", true);
    line(&[b"set fullspeedwhenloading ", on(is_fast)]);
    line(&[b"bind F6 \"cycle videosource\""]);
    let screenshots = word(&launch.paths.screenshots.join("openmsx"));
    line(&[
        b"bind F5 {screenshot [utils::get_next_numbered_filename ",
        &screenshots,
        b" \"[guess_title] \" \".png\"]}",
    ]);

    let mut pads = String::new();
    for (pad, port) in launch.pads.iter().zip(['a', 'b']) {
        add_pad(launch, pad, port, &mut pads);
    }
    out.extend(pads.bytes());
    out
}

fn write_files(launch: &Launch, file: &Path) -> io::Result<()> {
    fs::create_dir_all(launch.paths.screenshots.join("openmsx"))?;
    write(file, &script(launch))
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("openmsx");
    let shared = [home, paths.bios, paths.screenshots, parent(launch.rom)];
    let source = "from the emulator catalog or your package manager (openmsx)";
    let mut command = program::command(launch, "openmsx", &["openmsx"], &shared)
        .ok_or_else(|| Error::missing("openMSX", source))?;
    let file = &home.join("es-launch.tcl");
    write_files(launch, file).map_err(|error| {
        let message = format!("Cannot write the openMSX script: {error}");
        Error::new(Reason::InvalidConfiguration, message)
    })?;

    add_game(launch, &mut command);
    command.add([b"-script", bytes(file)]);
    command.set_variable("OPENMSX_HOME", bytes(home));
    command.is_closed_by_hotkey = true;
    Ok(command)
}
