// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.scummvm), Copyright (c) 2026 The Batocera Team.

//! `ScummVM`. A game is a folder, with a `.scummvm` file that has the identifier of the game, or its name.

use crate::files::{game_folder, list, write};
use crate::launch::{bytes, Command, Error, Launch, Reason};
use crate::program;
use es_utils::ini::Ini;
use std::path::{Path, PathBuf};
use std::{fs, io};

const DETECT: &[u8] = b"--auto-detect";

/// "monkey" or "scumm:monkey"
fn is_identifier(text: &[u8]) -> bool {
    let mut parts = text.split(|c| *c == b':');
    let is_right = |part: &[u8]| {
        let is_letter = |c: &u8| c.is_ascii_lowercase() || c.is_ascii_digit() || *c == b'-';
        !part.is_empty() && part.iter().all(is_letter)
    };
    parts.clone().count() <= 2 && parts.all(is_right)
}

/// What `ScummVM` takes as a game
fn target(rom: &Path) -> Vec<u8> {
    let mut file = PathBuf::from(rom);
    if rom.is_dir() {
        let mut files = list(rom);
        match files.find(|file| file.extension() == Some("scummvm".as_ref())) {
            Some(found) => file = found,
            None => return DETECT.into(),
        }
    }
    let is_space = |c: &u8| c.is_ascii_whitespace() || *c == b'\x0b';
    let text = fs::read(&file).unwrap_or_default();
    let start = text.iter().position(|c| !is_space(c));
    let end = text.iter().rposition(|c| !is_space(c));
    let identifier = match (start, end) {
        (Some(start), Some(end)) => text[start..=end].to_ascii_lowercase(),
        _ => file
            .file_stem()
            .map_or(Vec::new(), |s| bytes(s.as_ref()).into()),
    };
    if is_identifier(&identifier) {
        identifier
    } else {
        DETECT.into()
    }
}

/// The browser of files is the one of `ScummVM`: that of the desktop cannot be used with a pad
fn configure(file: &Path, folders: [&Path; 2]) -> io::Result<()> {
    for folder in folders {
        fs::create_dir_all(folder)?;
    }
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    ini.set(b"scummvm", b"gui_browser_native", b"false");
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let game = game_folder(launch.rom);
    let paths = &launch.paths;
    let home = &paths.configs.join("scummvm");
    let saves = &paths.saves.join("scummvm");
    let extra = &paths.bios.join("scummvm").join("extra");
    let shared = [home, saves, extra, paths.screenshots, game];
    let mut command = program::command(launch, "scummvm", &["scummvm"], &shared)
        .ok_or_else(|| Error::missing("ScummVM", "scummvm"))?;

    let configuration = &home.join("scummvm.ini");
    configure(configuration, [extra, saves]).map_err(|error| {
        let message = format!("Cannot write the ScummVM configuration: {error}");
        Error::new(Reason::InvalidConfiguration, message)
    })?;

    let settings = &launch.settings;
    command.add(["-f"]);
    command.add_joined(&[b"--config=", bytes(configuration)]);
    let [width, height] = launch.screen;
    if width > 0 && height > 0 {
        command.add([format!("--window-size={width},{height}")]);
    }
    for (option, key, usual) in [
        ("--scale-factor=", "scumm_scale", "3"),
        ("--scaler=", "scumm_scaler_mode", "normal"),
        ("--stretch-mode=", "scumm_stretch", ""),
        ("--renderer=", "scumm_renderer", "opengl"),
    ] {
        let value = settings.text(key, usual);
        if !value.is_empty() {
            command.add_joined(&[option.as_bytes(), value]);
        }
    }
    if let Some(language) = settings.get("scumm_language") {
        command.add([b"-q", language]);
    }
    if settings.is_on("scumm_subtitles", false) {
        command.add(["--subtitles"]);
    }
    for (option, key) in [
        ("--music-volume=", "scumm_music_volume"),
        ("--sfx-volume=", "scumm_sfx_volume"),
        ("--speech-volume=", "scumm_speech_volume"),
    ] {
        if let Some(value) = settings.get(key) {
            command.add_joined(&[option.as_bytes(), value]);
        }
    }

    let first = launch.pads.iter().find(|pad| pad.player == 1);
    let joystick = first.map_or(0, |pad| pad.index.max(0));
    command.add_joined(&[b"--logfile=", bytes(&home.join("scummvm.log"))]);
    command.add([format!("--joystick={joystick}")]);
    command.add_joined(&[b"--screenshotspath=", bytes(paths.screenshots)]);
    command.add_joined(&[b"--extrapath=", bytes(extra)]);
    command.add_joined(&[b"--savepath=", bytes(saves)]);
    command.add_joined(&[b"--path=", bytes(game)]);
    command.add([target(launch.rom)]);
    command.is_closed_by_hotkey = true; // it stops on Alt+F4
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn identifiers_are_checked() {
        for text in ["monkey", "scumm:monkey", "a-2"] {
            assert!(is_identifier(text.as_bytes()), "{text}");
        }
        for text in ["", ":", "a:", ":a", "a:b:c", "Monkey", "a b", "a\n"] {
            assert!(!is_identifier(text.as_bytes()), "{text}");
        }
    }
}
