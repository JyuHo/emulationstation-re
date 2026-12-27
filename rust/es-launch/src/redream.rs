// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.redream), Copyright (c) 2026 The Batocera Team.

//! Redream, for the Dreamcast. It reads its files next to its program: ES copies the program in the folder of its
//! configuration, where the player can put the `redream.key` of the premium version.

use crate::files::{parent, write};
use crate::gamepad::{guid_without_crc, Kind};
use crate::launch::{bytes, path, Command, Error, Launch, Pad, CATALOG};
use crate::program;
use std::fs::{self, Permissions};
use std::io;
use std::os::unix::fs::PermissionsExt;
use std::path::Path;

/// The names of ES and those of Redream, that has the layout of the Dreamcast
const BUTTONS: [(&str, &str); 7] = [
    ("a", "b"),
    ("b", "a"),
    ("x", "y"),
    ("y", "x"),
    ("start", "start"),
    ("select", "menu"),
    ("pageup", "turbo"),
];

/// Redream reads the Switch Pro pad in its own way
const NINTENDO_GUID: &[u8] = b"030000007e0500000920000011810000";
const NINTENDO_PROFILE: &str = "b:joy1,a:joy0,dpad_down:hat1,ljoy_left:-axis0,ljoy_right:+axis0,ljoy_up:-axis1,\
    ljoy_down:+axis1,ltrig:joy6,dpad_left:hat2,rtrig:joy7,dpad_right:hat3,turbo:joy8,start:joy9,dpad_up:hat0,y:joy2,\
    x:joy3,";

/// The options of ES, with the usual values
const OPTIONS: [(&str, &str, &str); 8] = [
    ("res=", "redreamResolution", "2"),
    ("aspect=", "redreamRatio", "4:3"),
    ("frameskip=", "redreamFrameSkip", "0"),
    ("vsync=", "redreamVsync", "0"),
    ("region=", "redreamRegion", "usa"),
    ("language=", "redreamLanguage", "english"),
    ("broadcast=", "redreamBroadcast", "ntsc"),
    ("cable=", "redreamCable", "vga"),
];

fn controls(pad: &Pad) -> String {
    if guid_without_crc(pad.guid) == guid_without_crc(NINTENDO_GUID) {
        return NINTENDO_PROFILE.into();
    }
    let mut text = String::new();
    for (name, control) in BUTTONS {
        if let Some(input) = pad.input(name).filter(|i| i.kind == Kind::Button) {
            text += &format!("{control}:joy{},", input.id);
        }
    }
    for (name, control) in [("l2", "ltrig"), ("r2", "rtrig")] {
        match pad.input(name) {
            Some(input) if input.kind == Kind::Button => {
                text += &format!("{control}:joy{},", input.id);
            }
            Some(input) if input.kind == Kind::Axis => {
                text += &format!("{control}:+axis{},", input.id);
            }
            _ => {}
        }
    }
    for (number, name) in ["up", "down", "left", "right"].iter().enumerate() {
        match pad.input(name) {
            Some(input) if input.kind == Kind::Button => {
                text += &format!("dpad_{name}:joy{},", input.id);
            }
            Some(input) if input.kind == Kind::Hat => {
                text += &format!("dpad_{name}:hat{number},");
            }
            _ => {}
        }
    }
    for (name, control) in [
        ("joystick1left", "ljoy_left:-axis0,ljoy_right:+axis0,"),
        ("joystick1up", "ljoy_up:-axis1,ljoy_down:+axis1,"),
    ] {
        if pad.input(name).is_some_and(|i| i.kind == Kind::Axis) {
            text += control;
        }
    }
    text
}

/// The lines that ES sets
fn lines(launch: &Launch) -> Vec<Vec<u8>> {
    let settings = &launch.settings;
    let mut lines = vec![
        [b"gamedir=", bytes(parent(launch.rom))].concat(),
        b"mode=exclusive fullscreen".into(),
        b"fullmode=exclusive fullscreen".into(),
    ];
    for (port, pad) in (0..4).zip(&launch.pads) {
        let index = if pad.index >= 0 { pad.index } else { port };
        let start = format!("port{port}=dev:{},desc:", 4 + index);
        lines.push([start.as_bytes(), pad.guid, b",type:controller"].concat());
        // one profile for the pads of the same model
        let mut others = launch.pads.iter().take(port as usize);
        if others.all(|other| other.guid != pad.guid) {
            let start = format!("profile{port}=name:");
            let usual = b",type:controller,deadzone:12,crosshair:1,";
            let controls = controls(pad);
            let pieces = [
                start.as_bytes(),
                pad.guid,
                usual,
                controls.as_bytes(),
                b"exit:f10",
            ];
            lines.push(pieces.concat());
        }
    }
    let [width, height] = launch.screen;
    if width > 0 && height > 0 {
        for (name, size) in [
            ("width", width),
            ("height", height),
            ("fullwidth", width),
            ("fullheight", height),
        ] {
            lines.push(format!("{name}={size}").into());
        }
    }
    for (start, option, usual) in OPTIONS {
        if start == "region=" {
            let renderer = settings.text("redreamRender", "gl_hle_perstrip");
            let has_start = renderer.starts_with(b"gl_") || renderer.starts_with(b"vk_");
            let start: &[u8] = if has_start { b"" } else { b"gl_" };
            lines.push([b"renderer=", start, renderer].concat());
        }
        lines.push([start.as_bytes(), settings.text(option, usual)].concat());
    }
    lines
}

fn key(line: &[u8]) -> &[u8] {
    let end = line.iter().position(|c| *c == b'=');
    &line[..end.unwrap_or(0)]
}

/// The lines of the player that ES does not set, then those of ES. The old pads would be other ones.
fn configuration(launch: &Launch, old: &[u8]) -> Vec<u8> {
    let lines = lines(launch);
    let is_kept = |line: &&[u8]| {
        let key = key(line);
        let is_pad = key.starts_with(b"port") || key.starts_with(b"profile");
        !line.is_empty() && !is_pad && lines.iter().all(|other| self::key(other) != key)
    };
    let kept = old.split(|c| *c == b'\n').filter(is_kept);
    let all = kept.chain(lines.iter().map(Vec::as_slice));
    all.flat_map(|line| [line, b"\n"].concat()).collect()
}

fn is_same(a: &Path, b: &Path) -> bool {
    let size = |file: &Path| fs::metadata(file).ok().map(|file| file.len());
    size(a) == size(b) && matches!((fs::read(a), fs::read(b)), (Ok(a), Ok(b)) if a == b)
}

fn write_files(launch: &Launch, home: &Path, program: &Path, copy: &Path) -> io::Result<()> {
    fs::create_dir_all(home)?;
    if !is_same(program, copy) {
        fs::copy(program, copy)?;
        fs::set_permissions(copy, Permissions::from_mode(0o755))?;
    }
    let file = &home.join("redream.cfg");
    let old = fs::read(file).unwrap_or_default();
    write(file, &configuration(launch, &old))
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("Redream")?;
    let found = program::command(launch, "redream", &["redream"], &[]);
    let found = found.filter(|command| command.arguments.len() == 1);
    let mut command = found.ok_or_else(|| Error::missing("Redream", CATALOG))?;

    let home = &launch.paths.configs.join("redream");
    let copy = &home.join("redream");
    write_files(launch, home, path(&command.arguments[0]), copy)
        .map_err(|error| Error::cannot_write("Redream", &error))?;

    command.arguments = vec![bytes(copy).into(), bytes(launch.rom).into()];
    command.folder = bytes(home).into();
    command.is_closed_by_hotkey = true;
    Ok(command)
}
