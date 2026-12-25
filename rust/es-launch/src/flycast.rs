// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! Flycast, for the Dreamcast and the NAOMI and Atomiswave arcade boards. ES gives its options with the command: Flycast
//! does not keep them, so what the player set in its menu is still there.

use crate::files::parent;
use crate::launch::{bytes, Command, Error, Launch, CATALOG_OR_PACKAGE};
use crate::program;
use std::fs;

/// What the player cannot change here: ES has its own pictures of the games, and nothing is sent to anybody
const FIXED: [&str; 4] = [
    "window:fullscreen=yes",
    "config:FetchBoxart=no",
    "config:DiscordPresence=no",
    "config:UploadCrashLogs=no",
];

/// The names of ES with the values of Flycast
type Choices = &'static [(&'static str, &'static str)];

/// The option of ES, the one of Flycast, and its choices
const OPTIONS: [(&str, &str, Choices); 4] = [
    (
        "flycast_renderer",
        "config:pvr.rend",
        &[
            ("opengl", "0"),
            ("opengl_accurate", "3"),
            ("vulkan", "4"),
            ("vulkan_accurate", "5"),
        ],
    ),
    (
        "flycast_resolution",
        "config:rend.Resolution",
        &[
            ("1x", "480"),
            ("2x", "960"),
            ("3x", "1440"),
            ("4x", "1920"),
            ("6x", "2880"),
        ],
    ),
    ("flycast_widescreen", "config:rend.WideScreen", &SWITCH),
    ("flycast_vsync", "config:rend.vsync", &SWITCH),
];
const SWITCH: [(&str, &str); 2] = [("true", "yes"), ("false", "no")];

/// The options of the player. An unknown choice leaves the one of Flycast.
fn options(launch: &Launch) -> Vec<String> {
    let mut options = Vec::new();
    for (key, name, choices) in OPTIONS {
        let value = launch.settings.get(key).unwrap_or_default();
        let mut choices = choices.iter();
        if let Some((_, value)) = choices.find(|(choice, _)| choice.as_bytes() == value) {
            options.push(format!("{name}={value}"));
        }
    }
    options
}

/// Each pad has the place that ES gives it, and a controller is there for each player
fn places(launch: &Launch) -> Vec<String> {
    let mut places = Vec::new();
    for (place, pad) in (0..4).zip(&launch.pads) {
        let index = if pad.index >= 0 { pad.index } else { place };
        places.push(format!("input:maple_sdl_joystick_{index}={place}"));
        places.push(format!("input:device{}=0", place + 1));
    }
    places
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let configs = &launch.paths.configs.join("flycast");
    let saves = &launch.paths.saves.join("dreamcast");
    let shared = [parent(launch.rom), launch.paths.bios, configs, saves];
    let mut command = program::command(launch, "flycast", &["flycast"], &shared)
        .ok_or_else(|| Error::missing("Flycast", CATALOG_OR_PACKAGE))?;
    // Flycast only makes its own folder in them
    for folder in [configs, saves] {
        fs::create_dir_all(folder).map_err(|error| Error::cannot_write("Flycast", &error))?;
    }
    for option in FIXED.iter().map(ToString::to_string) {
        command.add(["-config", &option]);
    }
    for option in options(launch).iter().chain(&places(launch)) {
        command.add(["-config", option]);
    }
    command.add([bytes(launch.rom)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(configs));
    command.set_variable("XDG_DATA_HOME", bytes(saves));
    command.set_variable("FLYCAST_BIOS_PATH", bytes(launch.paths.bios));
    command.is_closed_by_hotkey = true;
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::launch::tests::launch;
    use std::path::Path;

    #[test]
    fn only_the_known_choices_are_given() {
        let mut launch = launch("flycast", "/roms/cvs2.zip", Path::new("/c"));
        let layer = &mut launch.settings.layers[1];
        layer.insert(b"flycast_renderer", b"vulkan");
        layer.insert(b"flycast_resolution", b"9x");
        layer.insert(b"flycast_vsync", b"false");
        let options = options(&launch);
        assert_eq!(options, ["config:pvr.rend=4", "config:rend.vsync=no"]);
    }
}
