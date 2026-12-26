// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! Flycast, for the Dreamcast and the NAOMI and Atomiswave arcade boards. ES gives its options with the command: Flycast
//! does not keep them, so what the player set in its menu is still there.
//!
//! In a match, both computers must do the same thing at each image: the saves are empty, and the options that change the
//! game are set. Each Flycast sends its packets to ES, on the same computer.

use crate::files::parent;
use crate::launch::{bytes, Command, Error, Launch, Mode, Netplay, System, CATALOG_OR_PACKAGE};
use crate::program;
use std::fs;
use std::path::{Path, PathBuf};

/// What the player cannot change here: ES has its own pictures of the games, and nothing is sent to anybody
const FIXED: [&str; 4] = [
    "window:fullscreen=yes",
    "config:FetchBoxart=no",
    "config:DiscordPresence=no",
    "config:UploadCrashLogs=no",
];

/// The same machine for both players of a match
const MATCH: [&str; 23] = [
    "network:GGPO=yes",
    // the other values are wrong with the packets that ES puts together
    "network:GGPODelay=0",
    "network:GGPOChat=no",
    "network:Stats=no",
    "network:Enable=no",
    "network:EnableUPnP=no",
    "network:DCNet=no",
    "config:LuaFileName=es-versus.lua",
    "input:device1=0",
    "input:device2=0",
    "config:Dynarec.Enabled=yes",
    "config:Sh4Clock=200",
    "config:Dreamcast.Region=1",
    "config:Dreamcast.Broadcast=0",
    "config:Dreamcast.Language=1",
    "config:Dreamcast.AutoLoadState=no",
    "config:Dreamcast.AutoSaveState=no",
    "config:Dreamcast.RamMod32MB=no",
    "config:ForceFreePlay=yes",
    "config:UseReios=no",
    "config:FastGDRomLoad=no",
    "config:aica.DSPEnabled=no",
    "config:rend.WidescreenGameHacks=no",
];
/// Tells ES what the memory of the game says
const SCRIPT: &str = include_str!("flycast.lua");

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

/// Where this player is, and where to send the packets
fn sides(netplay: &Netplay) -> [String; 2] {
    let is_host = matches!(netplay.mode, Mode::Host);
    [
        format!("network:ActAsServer={}", if is_host { "yes" } else { "no" }),
        format!("network:server=127.0.0.1:{}", netplay.port),
    ]
}

/// The script, and saves without anything of the last match
fn prepare_match(configs: &Path, saves: &Path) -> std::io::Result<()> {
    if saves.exists() {
        fs::remove_dir_all(saves)?;
    }
    let folder = configs.join("flycast");
    fs::create_dir_all(&folder)?;
    fs::write(folder.join("es-versus.lua"), SCRIPT)
}

/// The file of Flycast: both players of a match must have the same
pub fn program(installed: &[&[u8]], system: &System) -> Option<PathBuf> {
    program::file(installed, "flycast", system)
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let configs = &launch.paths.configs.join("flycast");
    // what ES and the script say to each other: rust/es-utils/src/versus_script.rs
    let exchange = &launch.paths.cache.join("versus");
    let saves = &match launch.netplay {
        Some(_) => exchange.join("saves"),
        None => launch.paths.saves.join("dreamcast"),
    };
    let shared = [
        parent(launch.rom),
        launch.paths.bios,
        configs,
        saves,
        exchange,
    ];
    let mut command = program::command(launch, "flycast", &["flycast"], &shared)
        .ok_or_else(|| Error::missing("Flycast", CATALOG_OR_PACKAGE))?;
    if launch.netplay.is_some() {
        prepare_match(configs, saves).map_err(|error| Error::cannot_write("Flycast", &error))?;
    }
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
    if let Some(netplay) = &launch.netplay {
        for option in MATCH.map(String::from).iter().chain(&sides(netplay)) {
            command.add(["-config", option]);
        }
        command.set_variable("ES_VERSUS_FOLDER", bytes(exchange));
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
