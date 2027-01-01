// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The launcher of games, in safe Rust. It has its own crate for its licence, the LGPL as es-launcher: several of
//! its files are adapted from `batocera-launch`.

pub mod bezel;
pub mod command;
pub mod gamepad;
pub mod launch;

mod azahar;
mod cemu;
mod cemu_pads;
mod config;
mod cores;
mod dolphin;
mod dolphin_pads;
mod dolphin_profiles;
mod dolphin_shaders;
mod dolphin_wiimotes;
mod dosbox;
mod duckstation;
mod duckstation_bios;
mod duckstation_pads;
mod eden;
mod eden_pads;
mod files;
pub mod flycast;
mod hatari;
mod melonds;
mod mupen64plus;
mod mupen64plus_pads;
mod openmsx;
mod pcsx2;
mod pcsx2_pads;
mod ppsspp;
mod program;
mod redream;
pub mod retroarch;
mod retroarch_challenge;
mod retroarch_config;
mod retroarch_pads;
mod retroarch_session;
mod retroarch_video;
mod rpcs3;
mod rpcs3_pads;
mod scummvm;
mod sdl_mapping;
mod sdl_pads;
mod shadps4;
mod sony;
mod stella;
mod supermodel;
mod vice;
mod vita3k;
mod xbased;
mod xemu;
mod xenia;
mod ymir;

use launch::{Command, Error, Launch, Reason};

struct Emulator {
    /// In `es_systems.cfg`
    name: &'static str,
    /// Writes the configuration and gives the command
    start: fn(&Launch) -> Result<Command, Error>,
    /// It reads the pads with SDL. `RetroArch` has its own way.
    has_sdl: bool,
    /// Called when the emulator has stopped
    finish: fn(&Launch),
}

const fn emulator(name: &'static str, start: fn(&Launch) -> Result<Command, Error>) -> Emulator {
    let finish = |_: &Launch| ();
    Emulator {
        name,
        start,
        has_sdl: true,
        finish,
    }
}

const EMULATORS: [Emulator; 28] = [
    emulator("azahar", azahar::start),
    emulator("cemu", cemu::start),
    emulator("dolphin", dolphin::start),
    emulator("dosbox_staging", dosbox::start),
    emulator("duckstation", duckstation::start),
    emulator("eden", eden::start_eden),
    emulator("flycast", flycast::start),
    emulator("fritchii", eden::start_fritchii),
    emulator("hatari", hatari::start),
    emulator("melonds", melonds::start),
    emulator("mupen64plus", mupen64plus::start),
    emulator("openmsx", openmsx::start),
    emulator("pcsx2", pcsx2::start),
    emulator("ppsspp", ppsspp::start),
    emulator("redream", redream::start),
    Emulator {
        has_sdl: false,
        ..emulator("libretro", retroarch::start)
    },
    Emulator {
        has_sdl: false,
        ..emulator("retroarch", retroarch::start)
    },
    emulator("rpcs3", rpcs3::start),
    emulator("scummvm", scummvm::start),
    emulator("shadps4", shadps4::start),
    emulator("stella", stella::start),
    emulator("supermodel", supermodel::start),
    emulator("vice", vice::start),
    emulator("vita3k", vita3k::start),
    emulator("xbased", xbased::start),
    emulator("xenia-edge", xenia::start),
    emulator("ymir", ymir::start),
    Emulator {
        finish: xemu::finish,
        ..emulator("xemu", xemu::start)
    },
];

pub fn emulators() -> impl Iterator<Item = &'static str> {
    EMULATORS.iter().map(|emulator| emulator.name)
}

fn find(launch: &Launch) -> Option<&'static Emulator> {
    let mut emulators = EMULATORS.iter();
    emulators.find(|emulator| emulator.name.as_bytes() == launch.emulator)
}

/// Writes the configuration of the emulator, and gives the command that starts the game
pub fn start(launch: &Launch) -> Result<Command, Error> {
    let emulator = find(launch).ok_or_else(|| {
        let message = [b"No generator for emulator '", launch.emulator, b"'"];
        Error::new(Reason::UnknownEmulator, message.concat())
    })?;
    let mut command = (emulator.start)(launch)?;
    if emulator.has_sdl {
        command.set_pads(launch);
    }
    program::forward_environment(&mut command);
    Ok(command)
}

/// To call when the emulator has stopped, even if it failed
pub fn finish(launch: &Launch) {
    if let Some(emulator) = find(launch) {
        (emulator.finish)(launch);
    }
}
