// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.dosbox_staging), Copyright (c) 2026 The Batocera Team.

//! `DOSBox` Staging. A game is a folder: its own `dosbox.cfg`, `dosbox.conf` and `dosbox.bat` say how to start it.
//! Without them, the player gets a prompt in this folder.
//!
//! The scripts of the game can read `WORKDIR`, `RESDIR` (the folder of `DOSBox` in the configurations of ES, for what
//! the games share), `RESCONF` (its `dosbox-staging.conf`), `GAMECFG`, `GAMECONF` and `GAMEBAT`, as with Batocera.

use crate::files::{game_folder, list};
use crate::launch::{bytes, Command, Error, Launch};
use crate::program;
use std::path::{Path, PathBuf};

/// A file of a folder, whatever its case: those of DOS are often in capitals
fn find(folder: &Path, name: &str) -> Option<PathBuf> {
    list(folder).find(|file| {
        let is_named = file
            .file_name()
            .is_some_and(|found| found.eq_ignore_ascii_case(name));
        is_named && file.is_file()
    })
}

fn name(file: &Path) -> &[u8] {
    file.file_name().map_or(b"", |name| bytes(name.as_ref()))
}

/// Each "-c" is a command of DOS. Those with "set" leave variables for the scripts of the game.
fn add_set(command: &mut Command, variable: &str, value: &[u8]) {
    command.add(["-c"]);
    command.add_joined(&[b"set ", variable.as_bytes(), b"=", value]);
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let game = game_folder(launch.rom);
    let resources = &launch.paths.configs.join("dosbox");
    let names = ["dosbox-staging", "dosbox"];
    let mut command = program::command(launch, "dosbox_staging", &names, &[resources, game])
        .ok_or_else(|| {
            Error::missing(
                "DOSBox Staging",
                "with your package manager (dosbox-staging)",
            )
        })?;

    command.add([b"--fullscreen", &b"--working-dir"[..], bytes(game)]);
    add_set(&mut command, "WORKDIR", bytes(game));
    if resources.is_dir() {
        add_set(&mut command, "RESDIR", bytes(resources));
        if let Some(file) = find(resources, "dosbox-staging.conf") {
            add_set(&mut command, "RESCONF", bytes(&file));
        }
    }

    let configuration = find(game, "dosbox.cfg").map(|file| (file, "GAMECFG"));
    let configuration = configuration.or_else(|| Some((find(game, "dosbox.conf")?, "GAMECONF")));
    let script = find(game, "dosbox.bat");
    if let Some((file, variable)) = &configuration {
        command.add([b"--conf", name(file)]);
        add_set(&mut command, variable, name(file));
    }
    if let Some(file) = &script {
        command.add([name(file)]);
        add_set(&mut command, "GAMEBAT", name(file));
    }
    if configuration.is_some() || script.is_some() {
        // no logos, and it stops with the game
        command.add(["--set", "startup_verbosity=quiet", "--exit"]);
    } else {
        command.add(["-c", "@echo off", "-c", "mount c .", "-c", "c:"]);
    }

    command.folder = bytes(game).to_vec();
    command.is_closed_by_hotkey = true; // it stops on Ctrl+F9
    Ok(command)
}
