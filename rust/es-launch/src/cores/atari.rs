// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The computers and consoles of Atari, and the 3DO.

use crate::cores::Value::{Chosen, Fixed, IfChosen, Made, Same};
use crate::cores::{set_all, Core, Value, USUAL};
use crate::files::{parent, split_name};
use crate::launch::{bytes, Launch};
use crate::retroarch_config::Config;
use std::fs;
use std::os::unix::fs::symlink;
use std::path::PathBuf;

const STELLA: Core = Core {
    names: &["stella"],
    table: &[
        ("stella_console", Same("auto")),
        ("stella_palette", Same("standard")),
        ("stella_filter", Same("disabled")),
        ("stella_crop_hoverscan", Same("disabled")),
        ("stella_crop_voverscan", Same("0")),
        ("stella_ntsc_aspect", Same("par")),
        ("stella_pal_aspect", Same("par")),
        ("stella_stereo", Same("auto")),
        ("stella_phosphor", Same("auto")),
        ("stella_phosphor_blend", Same("60")),
        ("stella_paddle_mouse_sensitivity", Same("10")),
        ("stella_paddle_joypad_sensitivity", Same("3")),
        ("stella_paddle_analog_sensitivity", Same("20")),
        ("stella_paddle_analog_deadzone", Same("15")),
        ("stella_paddle_analog_absolute", Same("disabled")),
        ("stella_reload", Same("off")),
    ],
    ..USUAL
};

const HATARI_B: Core = Core {
    names: &["hatarib"],
    table: &[
        ("hatarib_statusbar", Fixed("0")),
        ("hatarib_fast_floppy", Fixed("1")),
        ("hatarib_show_welcome", Fixed("0")),
        ("hatarib_tos", Fixed("<etos1024k>")),
        ("hatarib_machine", Same("0")),
        ("hatarib_emutos_region", Chosen("hatarib_language", "-1")),
        ("hatarib_monitor", Same("1")),
        ("hatarib_cpu", Same("-1")),
        ("hatarib_cpu_clock", Same("-1")),
        ("hatarib_memory", Same("1024")),
        ("hatarib_pause_osk", Chosen("hatarib_pause", "2")),
        ("hatarib_aspect", Chosen("hatarib_ratio", "0")),
        ("hatarib_borders", Same("0")),
    ],
    options: set_hard_disk,
    // a hard disk is not opened: the core finds it in its folder
    game: |launch| match hard_disk(launch) {
        Some(_) => PathBuf::new(),
        None => launch.rom.into(),
    },
    ..USUAL
};

/// The extension of a game that is a hard disk
fn hard_disk(launch: &Launch) -> Option<Vec<u8>> {
    let extension = split_name(launch.rom).1.to_ascii_lowercase();
    matches!(&extension[..], b".hd" | b".gemdos").then_some(extension)
}

/// `RetroArch` only lets the core open the hard disks of its folder, in the BIOS: a link gives it the game
fn set_hard_disk(launch: &Launch, config: &mut Config) {
    let link = launch.paths.bios.join("hatarib/hdd");
    if fs::remove_file(&link).is_err() {
        let _ = fs::remove_dir(&link);
    }
    let Some(extension) = hard_disk(launch) else {
        config.remove("hatarib_hardimg");
        config.set("hatarib_hardtype", "0");
        config.set("hatarib_hardboot", "0");
        config.set("hatarib_hard_readonly", "1");
        return;
    };
    // without the link, the core shows its own error
    let _ = fs::create_dir_all(parent(&link));
    let _ = symlink(launch.rom, &link);
    config.set("hatarib_hardimg", "hatarib/hdd");
    config.set("hatarib_hardboot", "1");
    let is_image = extension == b".hd";
    let kind = match launch.settings.text("hatarib_drive", "") {
        _ if !is_image => "0", // a folder
        b"ACSI" => "2",
        b"SCSI" => "3",
        _ => "4",
    };
    config.set("hatarib_hardtype", kind);
    let is_protected = if is_image { "1" } else { "0" };
    config.set("hatarib_hard_readonly", is_protected);
}

// a game that starts on its side crashes the core
const HANDY: Core = Core {
    names: &["handy"],
    table: &[("handy_rot", Fixed("None"))],
    ..USUAL
};

const VIRTUAL_JAGUAR: Core = Core {
    names: &["virtualjaguar"],
    table: &[
        (
            "virtualjaguar_usefastblitter",
            Chosen("usefastblitter", "enabled"),
        ),
        ("virtualjaguar_bios", Chosen("bios_vj", "enabled")),
        ("virtualjaguar_internal_resolution", Same("1x")),
    ],
    ..USUAL
};

const OPERA: Core = Core {
    names: &["opera"],
    table: &[
        ("opera_dsp_threaded", Fixed("enabled")),
        (
            "opera_high_resolution",
            Chosen("high_resolution", "enabled"),
        ),
        (
            "opera_cpu_overclock",
            Chosen("cpu_overclock", "1.0x (12.50Mhz)"),
        ),
        ("opera_active_devices", Chosen("active_devices", "1")),
        ("opera_nvram_storage", Made(|launch| storage(launch))),
    ],
    ..USUAL
};

/// The games on several discs share their saves
fn storage<'a>(launch: &Launch<'a>) -> &'a [u8] {
    let rom = bytes(launch.rom).to_ascii_lowercase();
    let is_disc = rom.windows(4).any(|part| part == b"disc");
    let usual = if is_disc { "shared" } else { "per game" };
    launch.settings.text("opera_nvram_storage", usual)
}

// the players have the joystick of Atari
const ATARI_800: Core = Core {
    names: &["atari800"],
    options: |launch, config| {
        if launch.system_name == b"atari800" {
            set_all(launch, config, COMPUTER);
        } else {
            set_all(launch, config, CONSOLE);
        }
    },
    device: |_, player| matches!(player, 1 | 2).then_some(b"513"),
    ..USUAL
};

const CONSOLE: &[(&str, Value)] = &[
    ("atari800_system", Fixed("5200")),
    ("atari800_opt2", Same("disabled")),
];

const COMPUTER: &[(&str, Value)] = &[
    ("atari800_system", Same("800XL (64K)")),
    ("atari800_ntscpal", Same("NTSC")),
    ("atari800_sioaccel", Same("enabled")),
    (
        "atari800_artifacting_mode",
        Made(|launch| artifacts(launch)),
    ),
    ("atari800_resolution", IfChosen),
    ("atari800_internalbasic", Same("disabled")),
];

/// The option had another name
fn artifacts<'a>(launch: &Launch<'a>) -> &'a [u8] {
    let settings = &launch.settings;
    let is_on = settings.text("atari800_artifacting", "") == b"enabled";
    let usual = if is_on { "blue/brown 1" } else { "none" };
    settings.text("atari800_artifacting_mode", usual)
}

pub const CORES: &[Core] = &[STELLA, HATARI_B, HANDY, VIRTUAL_JAGUAR, OPERA, ATARI_800];
