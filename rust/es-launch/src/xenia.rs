// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.xenia_edge), Copyright (c) 2026 The Batocera Team.

//! Xenia Edge, for the Xbox 360: the version of Xenia for Linux. Its files are in `$XDG_DATA_HOME/Xenia`.
//!
//! A `.xbox360` file is a list: its first line is the path of the game, from the folder of the list.

use crate::config::section;
use crate::files::{name, parent, split_name, write};
use crate::launch::{bytes, path, Command, Error, Launch, Reason, CATALOG};
use crate::program;
use es_utils::ini::Ini;
use std::path::{Path, PathBuf};
use std::{fs, io};

enum Kind {
    /// A value that the player cannot change, as TOML writes it
    Fixed(&'static str),
    /// A number, or a word without quotes: the option and its usual value
    Plain(&'static str, &'static str),
    Text(&'static str, &'static str),
    Switch(&'static str, bool),
    Folder(fn(&Launch) -> PathBuf),
    /// The folder where Xenia finds this file
    Data,
    /// From the rate of the console: "50hz", "60hz" or "uncapped"
    Rate(fn(&[u8]) -> bool),
    /// True when the vertical synchronization is off
    WithoutSync,
}

use Kind::{Data, Fixed, Folder, Plain, Rate, Switch, Text, WithoutSync};

/// Each section with its keys
const SETTINGS: &[(&str, &[(&str, Kind)])] = &[
    ("APU", &[("apu", Text("xenia_edge_apu", "alsa"))]),
    (
        "CPU",
        &[
            // many games would never start
            ("break_on_unimplemented_instructions", Fixed("false")),
            (
                "disable_context_promotion",
                Switch("xenia_edge_disable_context_promotion", false),
            ),
        ],
    ),
    (
        "Content",
        &[("license_mask", Plain("xenia_edge_license", "1"))],
    ),
    (
        "Console",
        &[
            (
                "internal_display_resolution",
                Plain("xenia_edge_resolution", "8"),
            ), // 1080p
            ("user_country", Plain("xenia_edge_country", "103")),
            ("user_language", Plain("xenia_edge_language", "1")),
            ("widescreen", Switch("xenia_edge_widescreen", true)),
            ("use_50Hz_mode", Rate(|rate| rate == b"50hz")),
        ],
    ),
    (
        "Display",
        &[
            ("fullscreen", Fixed("true")),
            (
                "postprocess_scaling_and_sharpening",
                Text("xenia_edge_postprocess_scaling_and_sharpening", "bilinear"),
            ),
            (
                "postprocess_antialiasing",
                Text("xenia_edge_postprocess_antialiasing", "none"),
            ),
            (
                "postprocess_ffx_cas_additional_sharpness",
                Plain("xenia_edge_postprocess_ffx_cas_additional_sharpness", "0.0"),
            ),
            (
                "postprocess_ffx_fsr_sharpness_reduction",
                Plain("xenia_edge_postprocess_ffx_fsr_sharpness_reduction", "0.2"),
            ),
            ("present_letterbox", Fixed("true")),
        ],
    ),
    (
        "General",
        &[
            ("discord", Fixed("false")),
            ("apply_patches", Switch("xenia_edge_patches", false)),
        ],
    ),
    (
        "GPU",
        &[
            ("gpu", Fixed("\"vulkan\"")),
            ("framerate_limit", Plain("xenia_edge_vsync_fps", "0")), // none
            (
                "render_target_path",
                Text("xenia_edge_render_target_path", "performance"),
            ),
            (
                "occlusion_query",
                Text("xenia_edge_occlusion_query", "fast"),
            ),
            (
                "precise_interpolation",
                Switch("xenia_edge_precise_interpolation", true),
            ),
            (
                "async_shader_compilation",
                Switch("xenia_edge_async_shader_compilation", true),
            ),
            (
                "draw_resolution_scale_x",
                Plain("xenia_edge_resolution_scale", "1"),
            ),
            (
                "draw_resolution_scale_y",
                Plain("xenia_edge_resolution_scale", "1"),
            ),
            (
                "guest_display_refresh_cap",
                Rate(|rate| rate != b"uncapped"),
            ),
        ],
    ),
    (
        "GPU.Debug",
        &[
            (
                "texture_cache_memory_limit_hard",
                Plain("xenia_edge_limit_hard", "768"),
            ),
            (
                "texture_cache_memory_limit_render_to_texture",
                Plain("xenia_edge_limit_render_to_texture", "24"),
            ),
            (
                "texture_cache_memory_limit_soft",
                Plain("xenia_edge_limit_soft", "384"),
            ),
            (
                "texture_cache_memory_limit_soft_lifetime",
                Plain("xenia_edge_limit_soft_lifetime", "30"),
            ),
        ],
    ),
    (
        "HID",
        &[
            ("hid", Fixed("\"sdl\"")), // the only one that sees the pads as ES does
            (
                "left_stick_deadzone_percentage",
                Plain("xenia_edge_deadzone_left", "0.0"),
            ),
            (
                "right_stick_deadzone_percentage",
                Plain("xenia_edge_deadzone_right", "0.0"),
            ),
            ("vibration", Switch("xenia_edge_vibration", true)),
        ],
    ),
    (
        "Linux",
        &[
            // ES starts them by itself
            ("use_gamemode", Fixed("false")),
            ("use_mangohud", Fixed("false")),
        ],
    ),
    ("Memory", &[("protect_zero", Fixed("false"))]),
    (
        "Storage",
        &[
            ("storage_root", Data),
            ("content_root", Folder(saves)),
            ("cache_root", Folder(cache)),
            ("mount_scratch", Fixed("true")),
            ("mount_cache", Switch("xenia_edge_cache", true)),
        ],
    ),
    (
        "UI",
        &[
            ("guide_button", Fixed("false")),
            (
                "show_achievement_notification",
                Switch("xenia_edge_achievement", false),
            ),
        ],
    ),
    (
        "Vulkan",
        &[
            ("vulkan_sparse_shared_memory", Fixed("false")),
            ("vulkan_allow_present_mode_immediate", WithoutSync),
        ],
    ),
];

fn saves(launch: &Launch) -> PathBuf {
    launch.paths.saves.join("xbox360")
}

fn cache(launch: &Launch) -> PathBuf {
    launch.paths.cache.join("xenia-edge")
}

/// The game that a list gives
fn game(rom: &Path) -> Result<PathBuf, Error> {
    if split_name(rom).1 != b".xbox360" {
        return Ok(rom.into());
    }
    let list = fs::read(rom).unwrap_or_default();
    let mut line = list.split(|c| *c == b'\n').next().unwrap_or_default();
    while let [rest @ .., b'\r' | b' '] = line {
        line = rest;
    }
    while let [b'/' | b' ', rest @ ..] = line {
        line = rest;
    }
    let game = parent(rom).join(path(line));
    if line.is_empty() || !game.exists() {
        let message = [
            b"The game named in ",
            name(rom),
            b" was not found (",
            bytes(&game),
            b").",
        ];
        return Err(Error::new(Reason::Other, message.concat()));
    }
    Ok(game)
}

fn configure(launch: &Launch, data: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    let rate = settings.text("xenia_edge_guest_refresh_rate", "60hz");
    for (name, keys) in SETTINGS {
        let mut section = section(ini, name);
        for (key, kind) in *keys {
            match kind {
                Fixed(value) => section.set(key, value),
                Plain(name, usual) => section.set(key, settings.text(name, usual)),
                Text(name, usual) => section.set_text(key, settings.text(name, usual)),
                Switch(name, usual) => section.set_on(key, settings.is_on(name, *usual)),
                Data => section.set_text(key, bytes(data)),
                Folder(folder) => section.set_text(key, bytes(&folder(launch))),
                Rate(is_on) => section.set_on(key, is_on(rate)),
                WithoutSync => section.set_on(key, !settings.is_on("xenia_edge_vsync", true)),
            };
        }
    }
}

fn write_files(launch: &Launch, data: &Path) -> io::Result<()> {
    let file = &data.join("xenia-edge.config.toml");
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    configure(launch, data, &mut ini);
    for folder in [saves(launch), cache(launch), data.join("patches")] {
        fs::create_dir_all(folder)?;
    }
    write(file, &ini.to_text())?;
    program::make_portable(data)
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("Xenia")?;
    let game = game(launch.rom)?;
    let home = &launch.paths.configs.join("xenia-edge");
    let shared = [home, &saves(launch), launch.paths.cache, parent(launch.rom)];
    let names = ["xenia_edge", "xenia-edge"];
    let mut command = program::command(launch, "xenia-edge", &names, &shared)
        .ok_or_else(|| Error::missing("Xenia Edge", CATALOG))?;
    let data = program::settings_folder(&command, home.join("Xenia"), "");
    write_files(launch, &data).map_err(|error| Error::cannot_write("Xenia", &error))?;

    command.add([bytes(&game)]);
    command.set_variable("XDG_DATA_HOME", bytes(home));
    command.is_closed_by_hotkey = true;
    Ok(command)
}
