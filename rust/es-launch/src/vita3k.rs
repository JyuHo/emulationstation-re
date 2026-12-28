// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.vita3k), Copyright (c) 2026 The Batocera Team.

//! Vita3K, for the `PlayStation` Vita. The name of a game has its title in brackets, "Persona 4 [PCSG00004].zip": once
//! installed it starts by this title, and before that Vita3K installs the file.
//!
//! The storage of the console, with the installed games and their saves, is in the saves of ES.

use crate::config::section;
use crate::files::{link_folder, parent, split_name, write};
use crate::launch::{bytes, path, Command, Error, Launch, CATALOG};
use crate::program;
use es_utils::ini::Ini;
use es_utils::yaml::{quote, Yaml};
use std::path::Path;
use std::{fs, io};

/// What is in the brackets of the name, or nothing
fn title(rom: &Path) -> &[u8] {
    let (name, _) = split_name(rom);
    let start = name.iter().position(|c| *c == b'[');
    let end = name.iter().rposition(|c| *c == b']');
    match (start, end) {
        (Some(start), Some(end)) if start < end => &name[start + 1..end],
        _ => b"",
    }
}

/// The scale of the picture: "1", "1.5", ".5"...
fn scale(text: &[u8]) -> Vec<u8> {
    match text {
        [first, ..] if text.iter().all(|c| c.is_ascii_digit() || *c == b'.') => {
            let start: &[u8] = if *first == b'.' { b"0" } else { b"" };
            [start, text].concat()
        }
        _ => b"1".into(),
    }
}

enum Kind {
    Switch(bool),
    /// 1 when the player has not chosen
    Number,
    Text(&'static str),
}

/// The keys of the file, the options of ES and their usual values
const OPTIONS: [(&str, &str, Kind); 11] = [
    ("v-sync", "vita3k_vsync", Kind::Switch(true)),
    ("anisotropic-filtering", "vita3k_anisotropic", Kind::Number),
    ("screen-filter", "vita3k_filter", Kind::Text("Bilinear")),
    ("disable-surface-sync", "vita3k_surface", Kind::Switch(true)),
    (
        "async-pipeline-compilation",
        "vita3k_sync",
        Kind::Switch(true),
    ),
    (
        "fullscreen_hd_res_pixel_perfect",
        "vita3k_hd_pixel",
        Kind::Switch(false),
    ),
    ("high-accuracy", "vita3k_accuracy", Kind::Switch(false)),
    ("texture-cache", "vita3k_texture", Kind::Switch(true)),
    ("shader-cache", "vita3k_shader", Kind::Switch(true)),
    (
        "memory-mapping",
        "vita3k_mapping",
        Kind::Text("double-buffer"),
    ),
    ("sys-lang", "vita3k_system_language", Kind::Number),
];

fn configure(launch: &Launch, storage: &Path, yaml: &mut Yaml) {
    let settings = &launch.settings;
    let mut set = |key: &str, raw: &[u8]| yaml.set_raw(&[key.as_bytes()], raw);

    set("pref-path", &quote(bytes(storage)));
    set("initial-setup", b"false");
    set("boot-apps-full-screen", b"true");
    set("validation-layer", b"false");
    set("discord-rich-presence", b"false");
    set("show-welcome", b"false");
    set("check-for-updates-mode", b"0");
    set("log-level", b"6"); // none

    // Vita3K chooses by itself until the player does
    if let Some(backend @ (b"OpenGL" | b"Vulkan")) = settings.get("vita3k_gfxbackend") {
        set("backend-renderer", backend);
    }
    let resolution = settings.text("vita3k_resolution", "1");
    set("resolution-multiplier", &scale(resolution));
    for (key, option, kind) in OPTIONS {
        let value = match kind {
            Kind::Switch(usual) => settings.is_on(option, usual).to_string().into_bytes(),
            Kind::Number => settings.number(option, 1).to_string().into_bytes(),
            Kind::Text(usual) => quote(settings.text(option, usual)),
        };
        set(key, &value);
    }
}

fn write_files(launch: &Launch, home: &Path, storage: &Path, file: &Path) -> io::Result<()> {
    let mut yaml = Yaml::parse(&fs::read(file).unwrap_or_default());
    configure(launch, storage, &mut yaml);
    fs::create_dir_all(storage)?;
    write(file, &[b"---\n", &yaml.to_text()[..], b"...\n"].concat())?;

    // its window does not warn about the rights of an administrator
    let file = &home.join("gui-configs/CurrentSettings.ini");
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    section(&mut ini, "MainWindow").set_on("warnAdminPrivileges", false);
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let home = &launch.paths.configs.join("vita3k");
    let storage = &launch.paths.saves.join("psvita");
    let shared = [home, storage, parent(launch.rom)];
    let mut command = program::command(launch, "vita3k", &["Vita3K", "vita3k"], &shared)
        .ok_or_else(|| Error::missing("Vita3K", CATALOG))?;
    let settings = &program::settings_folder(&command, home.clone(), "portable");
    let file = &settings.join("config.yml");
    if cfg!(windows) {
        // beside its program, Vita3K does not read "pref-path"
        link_folder(&settings.join("fs"), storage);
    }
    write_files(launch, settings, storage, file)
        .map_err(|error| Error::cannot_write("Vita3K", &error))?;

    // "-w" and "-f": it keeps this file as it is, and asks nothing
    command.add([b"-F", b"-w", b"-f", b"-c", bytes(file)]);
    let title = title(launch.rom);
    let installed = storage.join("ux0/app").join(path(title));
    if !title.is_empty() && installed.is_dir() {
        command.add([b"-r", title]);
    } else {
        command.add([bytes(launch.rom)]);
    }
    // some games crash with Wayland
    if (launch.system.variable)("DISPLAY").is_some() {
        command.set_variable("SDL_VIDEODRIVER", b"x11");
        command.set_variable("QT_QPA_PLATFORM", b"xcb");
    }
    command.is_closed_by_hotkey = true;
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_title_is_in_the_brackets() {
        for (rom, expected) in [
            ("/a/Persona 4 [PCSG00004].zip", "PCSG00004"),
            ("/a/x [b] [c].zip", "b] [c"),
            ("/[a]/Game", ""),
            ("/a/]x[", ""),
            ("/a/x.[b]", ""),
        ] {
            assert_eq!(title(Path::new(rom)), expected.as_bytes(), "{rom}");
        }
    }

    #[test]
    fn the_scale_is_a_number() {
        for (text, expected) in [(".5", "0.5"), ("1.5", "1.5"), ("x2", "1"), ("", "1")] {
            assert_eq!(scale(text.as_bytes()), expected.as_bytes(), "{text}");
        }
    }
}
