// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! What ES gives to start a game, and what comes back: the command of the emulator.

use crate::gamepad::{self, Input};
use std::collections::BTreeMap;
use std::ffi::OsStr;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

/// The options of the player: those of the game win over those of the system, that win over the global ones
#[derive(Default)]
pub struct Settings<'a> {
    /// The game, the system, then the global ones
    pub layers: [BTreeMap<&'a [u8], &'a [u8]>; 3],
}

impl<'a> Settings<'a> {
    /// "auto" and an empty value mean that nothing is chosen
    pub fn get(&self, key: &str) -> Option<&'a [u8]> {
        let mut values = self.layers.iter().filter_map(|l| l.get(key.as_bytes()));
        values
            .find(|value| !matches!(**value, b"" | b"auto"))
            .copied()
    }

    pub fn text(&self, key: &str, fallback: &'a str) -> &'a [u8] {
        self.get(key).unwrap_or(fallback.as_bytes())
    }

    pub fn is_on(&self, key: &str, fallback: bool) -> bool {
        match self.get(key) {
            Some(b"1" | b"true" | b"on" | b"yes") => true,
            Some(b"0" | b"false" | b"off" | b"no") => false,
            _ => fallback,
        }
    }
}

/// The pad of a player
pub struct Pad<'a> {
    /// From 1
    pub player: i32,
    /// Its number for the SDL of the emulator, or -1
    pub index: i32,
    pub guid: &'a [u8],
    pub name: &'a [u8],
    pub inputs: Vec<Input<'a>>,
}

pub struct Paths<'a> {
    pub bios: &'a Path,
    pub saves: &'a Path,
    pub screenshots: &'a Path,
    /// It has a folder for each emulator: ES never writes in the configuration of the player
    pub configs: &'a Path,
}

/// What the launcher asks to the system
pub struct System {
    /// A variable of the environment
    pub variable: fn(&str) -> Option<Vec<u8>>,
    /// Whether ES may run this file
    pub is_executable: fn(&Path) -> bool,
}

pub struct Launch<'a> {
    pub emulator: &'a [u8],
    /// The game: a file, or a folder for some systems
    pub rom: &'a Path,
    pub settings: Settings<'a>,
    pub pads: Vec<Pad<'a>>,
    pub paths: Paths<'a>,
    /// The commands of the emulators that ES installed, by their name in the catalog
    pub installed: Vec<(&'a [u8], Vec<&'a [u8]>)>,
    /// The width and the height of the screen, 0 when they are not known
    pub screen: [i32; 2],
    pub system: System,
}

/// The process to start
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Command {
    /// The program, then its arguments
    pub arguments: Vec<Vec<u8>>,
    /// The variables to add to the environment
    pub environment: BTreeMap<Vec<u8>, Vec<u8>>,
    /// Where it starts. Empty for the folder of ES
    pub folder: Vec<u8>,
    /// ES closes it when a player holds the hotkey and presses Start: it cannot do it by itself
    pub is_closed_by_hotkey: bool,
}

impl Command {
    pub fn add<T: AsRef<[u8]>>(&mut self, arguments: impl IntoIterator<Item = T>) {
        let arguments = arguments.into_iter();
        self.arguments
            .extend(arguments.map(|argument| argument.as_ref().to_vec()));
    }

    /// Adds an argument made of several pieces, as "--path=" and a path
    pub fn add_joined(&mut self, pieces: &[&[u8]]) {
        self.arguments.push(pieces.concat());
    }

    /// Makes the emulator see the pads as ES does
    pub fn set_pads(&mut self, launch: &Launch) {
        let variables = gamepad::environment(launch.system.variable);
        self.environment
            .extend(variables.map(|(name, value)| (name.into(), value.into())));
        let pads = launch.pads.iter().filter(|pad| !pad.guid.is_empty());
        let lines: Vec<_> = pads
            .map(|pad| gamepad::sdl_line(pad.guid, pad.name, &pad.inputs))
            .collect();
        self.environment
            .insert(b"SDL_GAMECONTROLLERCONFIG".into(), lines.join(&b'\n'));
    }
}

/// Why a game cannot start. The numbers are those of `ErrorCode` in the launcher.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Reason {
    InvalidConfiguration = 202,
    UnknownEmulator = 203,
    EmulatorMissing = 204,
}

#[derive(Debug, PartialEq, Eq)]
pub struct Error {
    pub reason: Reason,
    /// For the player
    pub message: String,
}

impl Error {
    pub fn new(reason: Reason, message: impl Into<String>) -> Self {
        let message = message.into();
        Error { reason, message }
    }

    pub fn missing(emulator: &str, package: &str) -> Self {
        let how = "install it with your package manager";
        let message = format!("{emulator} is not installed: {how} ({package}).");
        Error::new(Reason::EmulatorMissing, message)
    }
}

pub fn path(text: &[u8]) -> &Path {
    Path::new(OsStr::from_bytes(text))
}

pub fn bytes(path: &Path) -> &[u8] {
    path.as_os_str().as_bytes()
}

#[cfg(test)]
pub mod tests {
    use super::*;

    /// A launch without options, where `/bin/<name>` is the only program
    pub fn launch<'a>(emulator: &'a str, rom: &'a str, configs: &'a Path) -> Launch<'a> {
        Launch {
            emulator: emulator.as_bytes(),
            rom: Path::new(rom),
            settings: Settings::default(),
            pads: Vec::new(),
            paths: Paths {
                bios: Path::new("/bios"),
                saves: Path::new("/saves"),
                screenshots: Path::new("/shots"),
                configs,
            },
            installed: Vec::new(),
            screen: [0, 0],
            system: System {
                variable: |name| (name == "PATH").then(|| b"/none::/bin".to_vec()),
                is_executable: |path| path.starts_with("/bin"),
            },
        }
    }

    #[test]
    fn the_game_wins_over_the_system() {
        let layer = |value| BTreeMap::from([(&b"key"[..], value)]);
        let mut settings = Settings {
            layers: [layer(&b"auto"[..]), layer(b"off"), layer(b"on")],
        };
        assert_eq!(settings.get("key"), Some(&b"off"[..]));
        assert!(!settings.is_on("key", true));
        settings.layers[0] = layer(b"later");
        assert!(settings.is_on("key", true) && !settings.is_on("key", false));
        assert_eq!(settings.text("other", "x"), b"x");
    }
}
