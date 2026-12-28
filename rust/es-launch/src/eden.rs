// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! Eden, for the Switch, and Fritchii, for the Switch 2: they have the same settings. Their folder "keys" is a link to
//! the folder "switch" of the BIOS, that must have `prod.keys`.

use crate::config::{load, set_qt, set_qt_on};
use crate::eden_pads;
use crate::files::{link_folder, parent, write};
use crate::launch::{bytes, Command, Error, Launch, Reason, CATALOG};
use crate::program;
use es_utils::ini::Ini;
use std::path::Path;
use std::{fs, io};

/// What is not the same in the two emulators
pub struct Edition {
    name: &'static str,
    id: &'static str,
    programs: [&'static str; 2],
    /// The folder of the console in the saves of ES
    saves: &'static str,
    /// The action that leaves the game, in the shortcuts
    pub exit: &'static str,
    /// The section that has the folder of the screenshots
    screenshots: &'static str,
    /// The keys of the video, the options of ES and their usual values
    video: [(&'static str, &'static str, &'static str); 7],
    docked: &'static str,
    /// This option is for all the players. With the number of a player after it, for this one only.
    pub rumble: &'static str,
}

const EDEN: Edition = Edition {
    name: "Eden",
    id: "eden",
    programs: ["eden", "eden-qt"],
    saves: "switch",
    exit: "Exit%20Eden",
    screenshots: "UI",
    video: [
        ("backend", "eden_backend", "1"),
        ("resolution_setup", "eden_resolution", "3"),
        ("use_vsync", "eden_vsync", "2"),
        ("aspect_ratio", "eden_ratio", "0"),
        ("anti_aliasing", "eden_antialiasing", "0"),
        ("scaling_filter", "eden_scaling", "1"),
        ("gpu_accuracy", "eden_accuracy", "1"),
    ],
    docked: "eden_docked",
    rumble: "eden_rumble",
};

const FRITCHII: Edition = Edition {
    name: "Fritchii",
    id: "fritchii",
    programs: ["lichii", "fritchii"],
    saves: "switch2",
    exit: "Exit%20Eglantine",
    screenshots: "",
    video: [
        ("backend", "fritchii_backend", "1"),
        ("resolution_setup", "fritchii_resolution", "3"),
        ("use_vsync", "fritchii_vsync", "2"),
        ("aspect_ratio", "fritchii_ratio", "0"),
        ("anti_aliasing", "fritchii_antialiasing", "0"),
        ("scaling_filter", "fritchii_scaling", "1"),
        ("gpu_accuracy", "fritchii_accuracy", "1"),
    ],
    docked: "fritchii_docked",
    rumble: "fritchii_rumble",
};

/// The numbers of the language and of the region of the console
fn language(locale: &[u8]) -> Option<(i32, i32)> {
    Some(match locale {
        b"ja_JP" => (0, 0),
        b"en_US" => (1, 1),
        b"fr_FR" => (2, 2),
        b"de_DE" => (3, 2),
        b"it_IT" => (4, 2),
        b"es_ES" => (5, 2),
        b"zh_CN" => (15, 4),
        b"ko_KR" => (7, 5),
        b"nl_NL" => (8, 2),
        b"pt_PT" => (9, 2),
        b"ru_RU" => (10, 2),
        b"zh_TW" => (16, 6),
        b"en_GB" => (12, 2),
        b"fr_CA" => (13, 1),
        b"es_MX" => (14, 1),
        b"pt_BR" => (17, 1),
        b"en_AU" => (12, 3),
        b"fr_BE" => (2, 2),
        b"fr_CH" => (2, 2),
        b"de_CH" => (3, 2),
        _ => return None,
    })
}

fn configure(launch: &Launch, edition: &Edition, ini: &mut Ini) {
    let settings = &launch.settings;
    for (key, option, usual) in edition.video {
        set_qt(ini, "Renderer", key, settings.text(option, usual));
    }
    // as on a television
    let is_docked = settings.is_on(edition.docked, true);
    let docked = if is_docked { "1" } else { "0" };
    set_qt(ini, "System", "use_docked_mode", docked);
    if let Some((language, region)) = language(&launch.locale()) {
        set_qt(ini, "System", "language_index", language.to_string());
        set_qt(ini, "System", "region_index", region.to_string());
    }
    for (key, is_on) in [("fullscreen", true), ("firstStart", false)] {
        set_qt_on(ini, "UI", key, is_on);
    }
    set_qt(ini, "UI", "confirmStop", "2"); // never asks
    for (key, is_on) in [
        ("check_for_updates", false),
        ("enable_discord_presence", false),
        ("hideInactiveMouse", true),
        ("select_user_on_boot", false),
        ("singleWindowMode", true),
    ] {
        set_qt_on(ini, "UI", key, is_on);
    }
    ini.set(
        edition.screenshots.as_bytes(),
        b"Screenshots\\screenshot_path",
        bytes(launch.paths.screenshots),
    );
    eden_pads::configure(launch, edition, ini);
}

fn write_files(launch: &Launch, edition: &Edition, home: &Path, data: &Path) -> io::Result<()> {
    let file = &home.join("qt-config.ini");
    let mut ini = load(file);
    configure(launch, edition, &mut ini);
    if cfg!(windows) {
        // where `XDG_DATA_HOME` puts them on Linux
        for (key, name) in [("nand_directory", "nand"), ("sdmc_directory", "sdmc")] {
            let folder = data.join(name);
            fs::create_dir_all(&folder)?; // Eden only takes those that exist
            set_qt(&mut ini, "Data%20Storage", key, bytes(&folder));
        }
    }
    fs::create_dir_all(data)?;
    fs::create_dir_all(launch.paths.screenshots)?;
    write(file, &ini.to_text())
}

fn start(launch: &Launch, edition: &Edition) -> Result<Command, Error> {
    launch.needs_x86_64(edition.name)?;
    let paths = &launch.paths;
    let home = &paths.configs.join(edition.id);
    let saves = &paths.saves.join(edition.saves);
    let shared = [
        home,
        saves,
        paths.bios,
        paths.screenshots,
        paths.cache,
        parent(launch.rom),
    ];
    let mut command = program::command(launch, edition.id, &edition.programs, &shared)
        .ok_or_else(|| Error::missing(edition.name, CATALOG))?;
    let data = saves.join(edition.id);
    let settings = program::settings_folder(&command, home.join(edition.id), "user/config");
    write_files(launch, edition, &settings, &data)
        .map_err(|error| Error::cannot_write(edition.name, &error))?;

    let keys = program::settings_folder(&command, data, "user").join("keys");
    link_folder(&keys, &paths.bios.join("switch"));
    if !keys.join("prod.keys").is_file() {
        let message =
            "Switch keys missing: copy prod.keys into the switch folder of the BIOS folder.";
        return Err(Error::new(Reason::Other, message));
    }
    command.add([b"-f", b"-g", bytes(launch.rom)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.set_variable("XDG_DATA_HOME", bytes(saves));
    command.set_variable("XDG_CACHE_HOME", bytes(paths.cache));
    Ok(command)
}

pub fn start_eden(launch: &Launch) -> Result<Command, Error> {
    start(launch, &EDEN)
}

pub fn start_fritchii(launch: &Launch) -> Result<Command, Error> {
    start(launch, &FRITCHII)
}
