// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! xbased, for the Xbox. It needs no file of the console: neither the boot ROM, nor the flash ROM, nor a hard disk.
//!
//! The options that the player chose in ES are arguments, that win over its own settings. It keeps the others, with those
//! of each game. Its file, `xbased.ini`, only gets what it reads nowhere else: the pads and the folder of the hard disk.

use crate::files::{parent, write};
use crate::launch::{bytes, Command, Error, Launch, CATALOG};
use crate::program;
use es_utils::text::trim_line;
use std::path::Path;
use std::{fs, io};

/// The options of ES, with their names for xbased. The values are the same.
const OPTIONS: [(&str, &str); 13] = [
    ("xbased_scale", "scale"),
    ("xbased_aspect", "aspect"),
    ("xbased_vsync", "vsync"),
    ("xbased_fxaa", "fxaa"),
    ("xbased_anisotropic", "aniso"),
    ("xbased_upscale", "upscale"),
    ("xbased_crt", "crt"),
    ("xbased_shaders", "shaders"),
    ("xbased_audio", "audio"),
    ("xbased_language", "lang"),
    ("xbased_pal60", "pal60"),
    ("xbased_network", "net"),
    ("xbased_showfps", "showfps"),
];

/// It opens the first four pads
const PADS: i32 = 4;

/// The key and the value of a line. Nothing for a comment
fn key_and_value(line: &[u8]) -> Option<(&[u8], &[u8])> {
    let line = trim_line(line);
    let equal = line.iter().position(|&byte| byte == b'=')?;
    let key = trim_line(&line[..equal]);
    (!key.starts_with(b"#")).then(|| (key, trim_line(&line[equal + 1..])))
}

/// Sets a key, and leaves the other lines as they are: some keys, as "mod", are there several times
fn set(lines: &mut Vec<Vec<u8>>, key: &str, value: &[u8]) {
    let is_key =
        |line: &Vec<u8>| key_and_value(line).is_some_and(|(name, _)| name == key.as_bytes());
    let place = lines.iter().position(is_key).unwrap_or(lines.len());
    lines.retain(|line| !is_key(line));
    lines.insert(place, [key.as_bytes(), b"=", value].concat());
}

fn configure(launch: &Launch, disk: &Path, text: &[u8]) -> Vec<u8> {
    let mut lines: Vec<_> = text
        .split(|&byte| byte == b'\n')
        .map(<[u8]>::to_vec)
        .collect();
    if lines.last().is_some_and(Vec::is_empty) {
        lines.pop(); // after the last end of line
    }

    set(&mut lines, "hdd", bytes(disk));
    for player in 1..=PADS {
        let key = format!("pad.p{player}");
        let values = lines.iter().filter_map(|line| key_and_value(line));
        let mut values = values.filter(|(name, _)| *name == key.as_bytes());
        // a wheel that the player chose in the menus of xbased stays
        if values.any(|(_, value)| value.starts_with(b"wheel")) {
            continue;
        }
        let mut pads = launch.pads.iter().filter(|pad| pad.player == player);
        let number = pads.next().map(|pad| pad.index + 1);
        let number = number.filter(|number| (1..=PADS).contains(number));
        let device = number.map_or("auto".into(), |number| format!("pad{number}"));
        set(&mut lines, &key, device.as_bytes());
    }

    lines.push(Vec::new());
    lines.join(&b'\n')
}

fn write_files(launch: &Launch, disk: &Path, file: &Path) -> io::Result<()> {
    fs::create_dir_all(disk)?;
    let text = fs::read(file).unwrap_or_default();
    write(file, &configure(launch, disk, &text))
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let home = &launch.paths.configs.join("xbased");
    let disk = &launch.paths.saves.join("xbox").join("xbased");
    let shared = [home, disk, parent(launch.rom)];
    let mut command = program::command(launch, "xbased", &["xbased"], &shared)
        .ok_or_else(|| Error::missing("xbased", CATALOG))?;
    let settings = program::settings_folder(&command, home.join("xbased"), "");
    write_files(launch, disk, &settings.join("xbased.ini"))
        .map_err(|error| Error::cannot_write("xbased", &error))?;

    command.add([bytes(launch.rom), b"fullscreen=1"]);
    for (option, name) in OPTIONS {
        if let Some(value) = launch.settings.get(option) {
            command.add_joined(&[name.as_bytes(), b"=", value]);
        }
    }
    command.set_variable("XDG_DATA_HOME", bytes(home));
    command.is_closed_by_hotkey = true;
    Ok(command)
}
