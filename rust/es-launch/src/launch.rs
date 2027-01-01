// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! What ES gives to start a game, and what comes back: the command of the emulator.

use crate::files::split_name;
use crate::gamepad::{self, Input};
use es_utils::decorations::{Kind, Search};
use es_utils::os::OsStrExt;
use std::collections::BTreeMap;
use std::ffi::OsStr;
use std::io;
use std::path::{Path, PathBuf};

/// The options of the player: those of the game win over those of the system, that win over the global ones
#[derive(Clone, Default)]
pub struct Settings<'a> {
    /// The game, the system, then the global ones
    pub layers: [BTreeMap<&'a [u8], &'a [u8]>; 3],
}

impl<'a> Settings<'a> {
    /// "auto" and an empty value mean that nothing is chosen
    pub fn get(&self, key: &str) -> Option<&'a [u8]> {
        self.get_bytes(key.as_bytes())
    }

    /// The same as `get`, for a key that is not UTF-8.
    pub fn get_bytes(&self, key: &[u8]) -> Option<&'a [u8]> {
        let mut values = self.layers.iter().filter_map(|l| l.get(key));
        values
            .find(|value| !matches!(**value, b"" | b"auto"))
            .copied()
    }

    pub fn text(&self, key: &str, fallback: &'a str) -> &'a [u8] {
        self.get(key).unwrap_or(fallback.as_bytes())
    }

    pub fn is_on(&self, key: &str, fallback: bool) -> bool {
        self.is_on_bytes(key.as_bytes(), fallback)
    }

    pub fn is_on_bytes(&self, key: &[u8], fallback: bool) -> bool {
        match self.get_bytes(key) {
            Some(b"1" | b"true" | b"on" | b"yes") => true,
            Some(b"0" | b"false" | b"off" | b"no") => false,
            _ => fallback,
        }
    }

    /// The options whose name starts with this text, without it
    pub fn starting_with(&self, start: &str) -> BTreeMap<&'a [u8], &'a [u8]> {
        self.starting_with_bytes(start.as_bytes())
    }

    pub fn starting_with_bytes(&self, start: &[u8]) -> BTreeMap<&'a [u8], &'a [u8]> {
        let is_set = |value: &[u8]| !matches!(value, b"" | b"auto");
        let options = self.layers.iter().rev().flatten();
        let options = options.filter_map(|(key, value)| {
            let name = key.strip_prefix(start)?;
            (!name.is_empty() && is_set(value)).then_some((name, *value))
        });
        options.collect() // the last ones win: those of the game
    }

    /// A whole number, without a "+" before it
    pub fn number(&self, key: &str, fallback: i32) -> i32 {
        self.number_bytes(key.as_bytes(), fallback)
    }

    /// The same as `number`, for a key that is not UTF-8. It reads a number like `std::from_chars` of C++:
    /// an optional '-' and digits, nothing else, and only when the whole value fits in an `int`.
    pub fn number_bytes(&self, key: &[u8], fallback: i32) -> i32 {
        let text = self.get_bytes(key).filter(|text| !text.starts_with(b"+"));
        let text = text.and_then(|text| std::str::from_utf8(text).ok());
        text.and_then(|text| text.parse().ok()).unwrap_or(fallback)
    }
}

/// The pad of a player
#[derive(Clone)]
pub struct Pad<'a> {
    /// From 1
    pub player: i32,
    /// Its number for the SDL of the emulator, or -1
    pub index: i32,
    pub guid: &'a [u8],
    pub name: &'a [u8],
    /// Its file in /dev/input, or nothing
    pub device: &'a [u8],
    pub inputs: Vec<Input<'a>>,
    /// The same ones as the driver "udev" numbers them, for `RetroArch`. None when it is not known.
    pub udev: Option<Vec<Input<'a>>>,
    /// What SDL knows of the pad, as in `SDL_GAMECONTROLLERCONFIG`. Empty when it does not know it
    pub mapping: &'a [u8],
}

impl<'a> Pad<'a> {
    pub fn input(&self, name: &str) -> Option<&Input<'a>> {
        let mut inputs = self.inputs.iter();
        inputs.find(|input| input.name == name.as_bytes())
    }
}

/// The saved state that the player starts from
#[derive(Clone)]
pub struct State<'a> {
    pub slot: Option<i32>,
    /// Empty when there is none
    pub file: &'a Path,
    /// It is the one of the last game, that the emulator saved by itself
    pub is_automatic: bool,
    /// The slot that the player used the last time, for a game that starts without a state
    pub last_slot: Option<i32>,
}

#[derive(Clone, Copy, PartialEq, Eq)]
pub enum Mode {
    Host,
    Client,
    Spectator,
}

/// A game with other players
#[derive(Clone)]
pub struct Netplay<'a> {
    pub mode: Mode,
    /// The computer that has started the game, for the others
    pub host: &'a [u8],
    pub port: i32,
    pub password: &'a [u8],
    /// Its number on a server between the players. It can be empty.
    pub session: &'a [u8],
    /// Empty for the one of the options
    pub nickname: &'a [u8],
    /// Between the two players of a match, in milliseconds. 0 when nobody has measured it
    pub ping: u16,
}

/// A game played for a ranking, or against a friend: everybody has the same settings, and nothing that helps
#[derive(Clone)]
pub struct Challenge<'a> {
    /// Where ES reads the score
    pub command_port: i32,
    /// Those of the core
    pub options: BTreeMap<&'a [u8], &'a [u8]>,
    /// The folder of its saves, in that of all the saves
    pub folder: &'a Path,
}

#[derive(Clone)]
pub struct Paths<'a> {
    pub bios: &'a Path,
    pub saves: &'a Path,
    pub screenshots: &'a Path,
    pub cache: &'a Path,
    /// It has a folder for each emulator: ES never writes in the configuration of the player
    pub configs: &'a Path,
    /// The folders of the sets of bezels
    pub decorations: Vec<&'a Path>,
    /// The libretro cores that ES installed. Empty when it has none
    pub cores: &'a Path,
    /// The folders of the filters and of the shaders of `RetroArch`
    pub filters: Vec<&'a Path>,
    pub shaders: Vec<&'a Path>,
}

/// What the launcher asks to the system
#[derive(Clone, Copy)]
pub struct System {
    /// A variable of the environment
    pub variable: fn(&str) -> Option<Vec<u8>>,
    /// Whether ES may run this file
    pub is_executable: fn(&Path) -> bool,
}

#[derive(Clone)]
pub struct Launch<'a> {
    pub emulator: &'a [u8],
    /// The variant of the emulator, for those that have several. It can be empty.
    pub core: &'a [u8],
    /// The system of the game in ES: "msx2", "c64"...
    pub system_name: &'a [u8],
    /// The game: a file, or a folder for some systems
    pub rom: &'a Path,
    pub settings: Settings<'a>,
    pub pads: Vec<Pad<'a>>,
    pub paths: Paths<'a>,
    pub state: State<'a>,
    pub netplay: Option<Netplay<'a>>,
    pub challenge: Option<Challenge<'a>>,
    /// The commands of the emulators that ES installed, by their name in the catalog
    pub installed: Vec<(&'a [u8], Vec<&'a [u8]>)>,
    /// The width and the height of the screen, 0 when they are not known
    pub screen: [i32; 2],
    /// The processor of the computer: some emulators only run on this one
    pub is_x86_64: bool,
    pub is_arm64: bool,
    pub system: System,
}

impl<'a> Launch<'a> {
    pub fn needs_x86_64(&self, emulator: &str) -> Result<(), Error> {
        if self.is_x86_64 {
            return Ok(());
        }
        let message = format!("{emulator} only runs on x86_64 computers.");
        Err(Error::new(Reason::Other, message))
    }

    /// The language and the country of the computer: "`fr_FR`"
    pub fn locale(&self) -> Vec<u8> {
        let mut name = (self.system.variable)("LANG").unwrap_or_default();
        name.truncate(5);
        name
    }

    /// The picture that ES draws around the game, over an emulator that cannot do it
    pub fn bezel(&self) -> Option<PathBuf> {
        let search = Search {
            roots: self.paths.decorations.clone(),
            system: self.system_name,
            game: split_name(self.rom).0,
            kind: Kind::Image,
        };
        search.find(self.settings.text("bezel", ""), true)
    }

    /// The pad of the first player, whatever its number
    pub fn first_pad(&self) -> Option<&Pad<'a>> {
        self.pads.iter().min_by_key(|pad| pad.player)
    }
}

/// The process to start
#[derive(Debug, Default, PartialEq, Eq)]
pub struct Command {
    /// The program, then its arguments
    pub arguments: Vec<Vec<u8>>,
    /// The commands to run before it, each with its arguments. The game starts even when they fail.
    pub before: Vec<Vec<Vec<u8>>>,
    /// The variables to add to the environment
    pub environment: BTreeMap<Vec<u8>, Vec<u8>>,
    /// Where it starts. Empty for the folder of ES
    pub folder: Vec<u8>,
    /// The picture that ES draws over it. Empty for none
    pub overlay: Vec<u8>,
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

    pub fn set_variable(&mut self, name: &str, value: &[u8]) {
        self.environment.insert(name.into(), value.into());
    }

    /// Makes the emulator see the pads as ES does
    pub fn set_pads(&mut self, launch: &Launch) {
        let variables = gamepad::environment(launch.system.variable);
        self.environment
            .extend(variables.map(|(name, value)| (name.into(), value.into())));
        let is_known = |guid| cfg!(windows) && gamepad::is_known_by_sdl(guid);
        let pads = launch.pads.iter();
        let pads = pads.filter(|pad| !pad.guid.is_empty() && !is_known(pad.guid));
        let lines: Vec<_> = pads
            .map(|pad| {
                let guid = match cfg!(windows) {
                    true => gamepad::guid_without_crc(pad.guid),
                    false => pad.guid.to_vec(),
                };
                gamepad::sdl_line(&guid, pad.name, &pad.inputs)
            })
            .collect();
        self.environment
            .insert(b"SDL_GAMECONTROLLERCONFIG".into(), lines.join(&b'\n'));
    }
}

/// Why a game cannot start. The numbers are those of `ErrorCode` in the launcher.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(i32)]
pub enum Reason {
    /// The game is not there, or is not one
    BadArguments = 201,
    InvalidConfiguration = 202,
    UnknownEmulator = 203,
    EmulatorMissing = 204,
    CoreMissing = 205,
    /// The message says it all
    Other = 250,
}

/// Where the player finds an emulator
pub const CATALOG: &str = "from the emulator catalog";
pub const CATALOG_OR_PACKAGE: &str = "from the emulator catalog or with your package manager";

#[derive(Debug, PartialEq, Eq)]
pub struct Error {
    pub reason: Reason,
    /// For the player. It can have a path that is not UTF-8.
    pub message: Vec<u8>,
}

impl Error {
    pub fn new(reason: Reason, message: impl Into<Vec<u8>>) -> Self {
        let message = message.into();
        Error { reason, message }
    }

    pub fn missing(emulator: &str, source: &str) -> Self {
        let message = format!("{emulator} is not installed: install it {source}.");
        Error::new(Reason::EmulatorMissing, message)
    }

    pub fn cannot_write(emulator: &str, error: &io::Error) -> Self {
        let message = format!("Cannot write the {emulator} configuration: {error}");
        Error::new(Reason::InvalidConfiguration, message)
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
            core: b"",
            system_name: b"",
            rom: Path::new(rom),
            settings: Settings::default(),
            pads: Vec::new(),
            paths: Paths {
                bios: Path::new("/bios"),
                saves: Path::new("/saves"),
                screenshots: Path::new("/shots"),
                cache: Path::new("/cache"),
                configs,
                decorations: Vec::new(),
                cores: Path::new(""),
                filters: Vec::new(),
                shaders: Vec::new(),
            },
            state: State {
                slot: None,
                file: Path::new(""),
                is_automatic: false,
                last_slot: None,
            },
            netplay: None,
            challenge: None,
            installed: Vec::new(),
            screen: [0, 0],
            is_x86_64: true,
            is_arm64: false,
            system: System {
                variable: |name| {
                    (name == "PATH").then(|| {
                        if cfg!(windows) {
                            b"/none;;/bin".to_vec()
                        } else {
                            b"/none::/bin".to_vec()
                        }
                    })
                },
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

    #[test]
    fn options_are_found_by_their_start() {
        let settings = Settings {
            layers: [
                BTreeMap::from([(&b"a.x"[..], &b"auto"[..]), (b"a.y", b"game")]),
                BTreeMap::from([(&b"a.x"[..], &b"system"[..]), (b"a.y", b"system")]),
                BTreeMap::from([(&b"a."[..], &b"1"[..]), (b"b.x", b"1")]),
            ],
        };
        let expected = BTreeMap::from([(&b"x"[..], &b"system"[..]), (b"y", b"game")]);
        assert_eq!(settings.starting_with("a."), expected);
    }

    #[test]
    fn numbers_are_strict() {
        for (text, number) in [
            ("-5", -5),
            ("07", 7),
            ("-07", -7),
            ("-0", 0),
            ("+5", 1),
            ("+0", 1),
            (" 5", 1),
            ("5 ", 1),
            ("-", 1),
            ("", 1),
            ("5x", 1),
            ("2147483647", 2147483647),
            ("-2147483648", -2147483648),
            ("2147483648", 1),
            ("-2147483649", 1),
            ("99999999999", 1),
            ("١", 1),
        ] {
            let layer = BTreeMap::from([(&b"key"[..], text.as_bytes())]);
            let settings = Settings {
                layers: [layer, BTreeMap::new(), BTreeMap::new()],
            };
            assert_eq!(settings.number("key", 1), number, "{text}");
        }
        let bytes = BTreeMap::from([(&b"\xFF"[..], &b"true"[..])]);
        let settings = Settings {
            layers: [bytes, BTreeMap::new(), BTreeMap::new()],
        };
        assert_eq!(settings.get_bytes(b"\xFF"), Some(&b"true"[..]));
        assert!(settings.is_on_bytes(b"\xFF", false));
    }
}
