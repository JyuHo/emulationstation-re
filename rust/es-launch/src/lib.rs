// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The launcher of games, in safe Rust. It has its own crate for its licence, the LGPL as es-launcher: several of
//! its files are adapted from `batocera-launch`.

pub mod gamepad;
pub mod launch;
pub mod retroarch;

mod dosbox;
mod files;
mod program;
mod scummvm;
mod stella;

use launch::{Command, Error, Launch, Reason};

type Start = fn(&Launch) -> Result<Command, Error>;

/// The emulators by their name in `es_systems.cfg`. The other ones are still in C++.
const EMULATORS: [(&str, Start); 3] = [
    ("dosbox_staging", dosbox::start),
    ("scummvm", scummvm::start),
    ("stella", stella::start),
];

pub fn emulators() -> impl Iterator<Item = &'static str> {
    EMULATORS.iter().map(|(name, _)| *name)
}

/// Writes the configuration of the emulator, and gives the command that starts the game
pub fn start(launch: &Launch) -> Result<Command, Error> {
    let mut emulators = EMULATORS.iter();
    let emulator = emulators.find(|(name, _)| name.as_bytes() == launch.emulator);
    let (_, start) = emulator.ok_or_else(|| {
        let name = String::from_utf8_lossy(launch.emulator);
        Error::new(
            Reason::UnknownEmulator,
            format!("No generator for emulator '{name}'"),
        )
    })?;
    let mut command = start(launch)?;
    command.set_pads(launch);
    program::forward_environment(&mut command);
    Ok(command)
}
