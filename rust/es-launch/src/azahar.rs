// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.azahar), Copyright (c) 2026 The Batocera Team.

//! Azahar, for the Nintendo 3DS. Its settings are in `$XDG_CONFIG_HOME/azahar-emu`, and the SD card with the saves in
//! `$XDG_DATA_HOME/azahar-emu`.

use crate::config::Value::{self, Chosen, Fixed, Switch};
use crate::config::{load, set_qt, set_qt_on};
use crate::files::{parent, write};
use crate::gamepad::Kind;
use crate::launch::{bytes, Command, Error, Launch, Pad, CATALOG_OR_PACKAGE};
use crate::program;
use es_utils::ini::Ini;
use std::path::Path;
use std::{fs, io};

const SETTINGS: &[(&str, &[(&str, Value)])] = &[
    (
        "Core",
        &[("cpu_clock_percentage", Chosen("azahar_cpu_clock", "100"))],
    ),
    (
        "UI",
        &[
            ("fullscreen", Fixed("true")),
            ("display_titlebar", Fixed("false")),
            ("first_start", Fixed("false")),
            ("hide_mouse", Fixed("true")),
            ("confirmClose", Fixed("false")),
            ("confirm_before_closing", Fixed("false")),
            ("enable_discord_presence", Fixed("false")),
            ("callout_flags", Fixed("1")),
        ],
    ),
    // ES loads the states with these keys
    (
        "Shortcuts\\Main Window\\Quick Load",
        &[("KeySeq", Fixed("Ctrl+F2"))],
    ),
    (
        "Shortcuts\\Main Window\\Load from Newest Non-Quicksave Slot",
        &[("KeySeq", Fixed("Ctrl+V"))],
    ),
    (
        "Miscellaneous",
        &[("check_for_update_on_start", Fixed("false"))],
    ),
    (
        "Renderer",
        &[
            ("graphics_api", Chosen("azahar_graphics_api", "1")), // OpenGL
            ("use_hw_shader", Switch("azahar_use_hw_shader", false)),
            (
                "shaders_accurate_mul",
                Switch("azahar_accurate_multiplication", false),
            ),
            ("use_shader_jit", Switch("azahar_use_shader_jit", true)),
            (
                "async_shader_compilation",
                Switch("azahar_async_shader_compilation", false),
            ),
            (
                "async_presentation",
                Switch("azahar_async_presentation", false),
            ),
            ("use_vsync", Switch("azahar_use_vsync", true)),
            ("resolution_factor", Chosen("azahar_resolution_factor", "1")),
            ("texture_filter", Chosen("azahar_texture_filter", "0")),
            (
                "use_disk_shader_cache",
                Switch("azahar_use_disk_shader_cache", true),
            ),
        ],
    ),
    (
        "Audio",
        &[(
            "enable_audio_stretching",
            Switch("azahar_audio_stretching", true),
        )],
    ),
];

/// The buttons of the console, with the inputs of ES
const BUTTONS: [(&str, &str); 15] = [
    ("button_a", "a"),
    ("button_b", "b"),
    ("button_x", "x"),
    ("button_y", "y"),
    ("button_up", "up"),
    ("button_down", "down"),
    ("button_left", "left"),
    ("button_right", "right"),
    ("button_l", "pageup"),
    ("button_r", "pagedown"),
    ("button_start", "start"),
    ("button_select", "select"),
    ("button_zl", "l2"),
    ("button_zr", "r2"),
    ("button_home", "hotkey"),
];

/// The region of the console, or -1 for that of the game
fn region(locale: &[u8]) -> i32 {
    match locale {
        b"ja_JP" => 0,
        b"en_US" => 1,
        b"de_DE" | b"es_ES" | b"fr_FR" | b"it_IT" | b"hu_HU" | b"pt_PT" | b"ru_RU" => 2,
        b"en_AU" => 3,
        b"zh_CN" => 4,
        b"ko_KR" => 5,
        b"zh_TW" => 6,
        _ => -1,
    }
}

/// An input of ES, or nothing when the pad does not have it
fn button(pad: &Pad, name: &str) -> Option<String> {
    let input = pad.input(name)?;
    let id = input.id;
    Some(match input.kind {
        Kind::Button => format!("button:{id}"),
        Kind::Hat => {
            let direction = match input.value {
                1 => "up",
                2 => "right",
                4 => "down",
                8 => "left",
                _ => "unknown",
            };
            format!("hat:{id},direction:{direction}")
        }
        Kind::Axis => {
            let sign = if input.value < 0 { '-' } else { '+' };
            format!("axis:{id},direction:{sign},threshold:0.5")
        }
        Kind::Key => return None,
    })
}

fn stick(pad: &Pad, left: &str, up: &str) -> Option<String> {
    let axis = |name| pad.input(name).filter(|input| input.kind == Kind::Axis);
    Some(format!("axis_x:{},axis_y:{}", axis(left)?.id, axis(up)?.id))
}

fn configure_pad(ini: &mut Ini, pad: &Pad) {
    let mut bind = |name: &str, binding: Option<String>| {
        let binding = binding.map_or(Vec::new(), |binding| {
            [
                binding.as_bytes(),
                b",guid:",
                pad.guid,
                b",port:0,engine:sdl",
            ]
            .concat()
        });
        let key = format!("profiles\\1\\{name}");
        set_qt(ini, "Controls", &key, [b"\"", &binding[..], b"\""].concat());
    };
    for (name, input) in BUTTONS {
        bind(name, button(pad, input));
    }
    bind("circle_pad", stick(pad, "joystick1left", "joystick1up"));
    bind("c_stick", stick(pad, "joystick2left", "joystick2up"));
}

fn configure(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    // the layout, then whether the screens are swapped
    let layout = settings.text("azahar_screen_layout", "0-false");
    let mut parts = layout.splitn(2, |c| *c == b'-');
    set_qt(
        ini,
        "Layout",
        "layout_option",
        parts.next().unwrap_or_default(),
    );
    set_qt(
        ini,
        "Layout",
        "swap_screen",
        parts.next().unwrap_or(b"false"),
    );
    let proportion = settings.text("azahar_large_screen_proportion", "4");
    set_qt(ini, "Layout", "large_screen_proportion", proportion);
    let is_new = settings.is_on("azahar_is_new_3ds", false);
    set_qt_on(ini, "System", "is_new_3ds", is_new);
    let region = region(&launch.locale()).to_string();
    set_qt(ini, "System", "region_value", region);

    for (section, keys) in SETTINGS {
        for (key, value) in *keys {
            set_qt(ini, section, key, value.text(settings));
        }
        if *section == "UI" {
            let screenshots = bytes(launch.paths.screenshots);
            set_qt(ini, section, "Paths\\screenshot_path", screenshots);
        }
    }

    // "<anything>-normal" loads the textures when they are needed, else they are all loaded before
    let textures = settings.text("azahar_custom_textures", "0");
    let (has_textures, is_normal) = (textures != b"0", textures.ends_with(b"-normal"));
    set_qt_on(ini, "Utility", "custom_textures", has_textures);
    set_qt_on(
        ini,
        "Utility",
        "async_custom_loading",
        has_textures && is_normal,
    );
    set_qt_on(
        ini,
        "Utility",
        "preload_textures",
        has_textures && !is_normal,
    );

    // the profile that Azahar makes the first time
    if ini.get(b"Controls", b"profiles\\size").is_none() {
        set_qt(ini, "Controls", "profile", "0");
        set_qt(ini, "Controls", "profiles\\1\\name", "default");
        set_qt(ini, "Controls", "profiles\\size", "1");
    }
    if let Some(pad) = launch.first_pad() {
        configure_pad(ini, pad);
    }
}

/// The memories of the console, where `XDG_DATA_HOME` puts them on Linux
fn set_storage(ini: &mut Ini, folder: &Path) -> io::Result<()> {
    let section = "Data%20Storage";
    set_qt_on(ini, section, "use_custom_storage", true);
    for (key, name) in [("nand_directory", "nand/"), ("sdmc_directory", "sdmc/")] {
        let folder = folder.join(name);
        fs::create_dir_all(&folder)?; // Azahar only takes those that exist
        set_qt(ini, section, key, bytes(&folder));
    }
    Ok(())
}

fn write_files(launch: &Launch, settings: &Path, saves: &Path) -> io::Result<()> {
    let file = &settings.join("qt-config.ini");
    let mut ini = load(file);
    configure(launch, &mut ini);
    if cfg!(windows) {
        set_storage(&mut ini, &saves.join("azahar-emu"))?;
    }
    fs::create_dir_all(saves)?;
    fs::create_dir_all(launch.paths.screenshots)?;
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("azahar");
    let saves = &paths.saves.join("3ds");
    let shared = [
        home,
        saves,
        paths.screenshots,
        paths.cache,
        parent(launch.rom),
    ];
    let mut command = program::command(launch, "azahar", &["azahar", "azahar-qt"], &shared)
        .ok_or_else(|| Error::missing("Azahar", CATALOG_OR_PACKAGE))?;
    let settings = program::settings_folder(&command, home.join("azahar-emu"), "user/config");
    write_files(launch, &settings, saves).map_err(|error| Error::cannot_write("Azahar", &error))?;

    command.add([bytes(launch.rom)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.set_variable("XDG_DATA_HOME", bytes(saves));
    command.set_variable("XDG_CACHE_HOME", bytes(paths.cache));
    command.is_closed_by_hotkey = true;
    Ok(command)
}
