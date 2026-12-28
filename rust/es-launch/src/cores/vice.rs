// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The computers of Commodore, with the cores of VICE.

use crate::cores::Value::{Auto, Chosen, Fixed, Same};
use crate::cores::{enabled, set_all, Core, Value, USUAL};
use crate::files::At;
use crate::launch::Launch;
use crate::retroarch_config::Config;

/// `JiffyDOS` makes the disks faster. It needs all of its files: the core turns off a drive without its own.
fn set_fast_disks(launch: &Launch, config: &mut Config, computer: &[&str]) {
    let drives = [
        "JiffyDOS_1541-II.bin",
        "JiffyDOS_1571_repl310654.bin",
        "JiffyDOS_1581.bin",
    ];
    let folder = launch.paths.bios.at("vice");
    let mut files = drives.iter().chain(computer);
    let is_complete = files.all(|file| folder.at(file).exists());
    config.set("vice_jiffydos", enabled(is_complete));
}

const COMMON: &[(&str, Value)] = &[
    ("vice_autoloadwarp", Fixed("enabled")),
    ("vice_datasette_hotkeys", Fixed("disabled")),
    ("vice_read_vicerc", Fixed("disabled")),
    ("vice_Controller", Fixed("joystick")),
    ("vice_turbo_fire", Fixed("disabled")),
];

/// The keys of the Commodore 64 on the buttons, then its options
const C64_OPTIONS: &[(&str, Value)] = &[
    ("vice_mapper_a", Fixed("---")),
    ("vice_mapper_aspect_ratio_toggle", Fixed("---")),
    ("vice_mapper_b", Fixed("---")),
    ("vice_mapper_joyport_switch", Fixed("RETROK_F10")),
    ("vice_mapper_l", Fixed("RETROK_ESCAPE")),
    ("vice_mapper_l2", Fixed("RETROK_F11")),
    ("vice_mapper_l3", Fixed("SWITCH_JOYPORT")),
    ("vice_mapper_ld", Fixed("---")),
    ("vice_mapper_ll", Fixed("---")),
    ("vice_mapper_lr", Fixed("---")),
    ("vice_mapper_lu", Fixed("---")),
    ("vice_mapper_r", Fixed("RETROK_PAGEUP")),
    ("vice_mapper_r2", Fixed("RETROK_LSHIFT")),
    ("vice_mapper_rd", Fixed("RETROK_F7")),
    ("vice_mapper_reset", Fixed("---")),
    ("vice_mapper_rl", Fixed("RETROK_F3")),
    ("vice_mapper_rr", Fixed("RETROK_F5")),
    ("vice_mapper_ru", Fixed("RETROK_F1")),
    ("vice_mapper_select", Fixed("TOGGLE_VKBD")),
    ("vice_mapper_start", Fixed("RETROK_RETURN")),
    ("vice_mapper_statusbar", Fixed("RETROK_F9")),
    ("vice_mapper_vkbd", Fixed("RETROK_F12")),
    ("vice_mapper_warp_mode", Fixed("RETROK_F11")),
    ("vice_mapper_turbo_fire_toggle", Fixed("RETROK_RCTRL")),
    ("vice_mapper_x", Fixed("RETROK_RCTRL")),
    ("vice_mapper_y", Fixed("RETROK_SPACE")),
    ("vice_c64_model", Chosen("c64_model", "C64 PAL auto")),
    ("vice_aspect_ratio", Same("pal")),
    ("vice_crop", Auto("vice_zoom_mode", "auto_disable")),
    ("vice_zoom_mode", Fixed("deprecated")),
    ("vice_external_palette", Same("colodore")),
    ("vice_retropad_options", Same("jump")),
    ("vice_joyport", Same("2")),
    ("vice_joyport_type", Same("1")),
    ("vice_ram_expansion_unit", Same("none")),
    (
        "vice_physical_keyboard_pass_through",
        Chosen("vice_keyboard_pass_through", "disabled"),
    ),
];

fn set_c64(launch: &Launch, config: &mut Config) {
    let model = launch.settings.text("c64_model", "");
    let is_portable = model.starts_with(b"C64SX");
    let file = if is_portable {
        "JiffyDOS_SX-64.bin"
    } else {
        "JiffyDOS_C64.bin"
    };
    set_fast_disks(launch, config, &[file]);
    set_all(launch, config, COMMON);
    set_all(launch, config, C64_OPTIONS);
}

const C64: Core = Core {
    names: &["vice_x64"],
    options: set_c64,
    config: |_, config| {
        config.set("input_player1_analog_dpad_mode", "3");
        config.set("input_player2_analog_dpad_mode", "3");
    },
    ..USUAL
};

const C64_ACCURATE: Core = Core {
    names: &["vice_x64sc"],
    options: set_c64,
    ..USUAL
};

const SUPER_CPU: Core = Core {
    names: &["vice_xscpu64"],
    options: |launch, config| {
        set_fast_disks(launch, config, &[]);
        set_all(launch, config, COMMON);
        set_all(launch, config, C64_OPTIONS);
    },
    ..USUAL
};

const C128: Core = Core {
    names: &["vice_x128"],
    options: |launch, config| {
        set_fast_disks(launch, config, &["JiffyDOS_C64.bin", "JiffyDOS_C128.bin"]);
        set_all(launch, config, COMMON);
        set_all(launch, config, C128_OPTIONS);
    },
    ..USUAL
};

const C128_OPTIONS: &[(&str, Value)] = &[
    ("vice_c128_model", Chosen("c128_model", "C128 PAL")),
    ("vice_aspect_ratio", Same("pal")),
    ("vice_crop", Auto("vice_zoom_mode", "auto_disable")),
    ("vice_zoom_mode", Fixed("deprecated")),
    ("vice_external_palette", Same("colodore")),
    ("vice_retropad_options", Same("disabled")),
    ("vice_joyport", Same("2")),
    ("vice_joyport_type", Same("1")),
    ("vice_c128_ram_expansion_unit", Same("none")),
    (
        "vice_physical_keyboard_pass_through",
        Chosen("vice_keyboard_pass_through", "disabled"),
    ),
];

const VIC_20: Core = Core {
    names: &["vice_xvic"],
    options: |launch, config| {
        set_all(launch, config, COMMON);
        set_all(launch, config, VIC_20_OPTIONS);
    },
    ..USUAL
};

const VIC_20_OPTIONS: &[(&str, Value)] = &[
    ("vice_vic20_model", Chosen("vic20_model", "VIC20 PAL auto")),
    ("vice_aspect_ratio", Same("pal")),
    ("vice_crop", Auto("vice_zoom_mode", "auto_disable")),
    ("vice_zoom_mode", Fixed("deprecated")),
    ("vice_vic20_external_palette", Same("colodore_vic")),
    ("vice_retropad_options", Same("disabled")),
    ("vice_joyport_type", Same("1")),
    (
        "vice_physical_keyboard_pass_through",
        Chosen("vice_keyboard_pass_through", "disabled"),
    ),
];

const PLUS_4: Core = Core {
    names: &["vice_xplus4"],
    options: |launch, config| {
        set_all(launch, config, COMMON);
        set_all(launch, config, PLUS_4_OPTIONS);
    },
    ..USUAL
};

const PLUS_4_OPTIONS: &[(&str, Value)] = &[
    ("vice_plus4_model", Chosen("plus4_model", "PLUS4 PAL")),
    ("vice_aspect_ratio", Same("pal")),
    ("vice_crop", Auto("vice_zoom_mode", "auto_disable")),
    ("vice_zoom_mode", Fixed("deprecated")),
    ("vice_plus4_external_palette", Same("colodore_ted")),
    ("vice_retropad_options", Same("disabled")),
    ("vice_joyport", Same("2")),
    ("vice_joyport_type", Same("1")),
    (
        "vice_physical_keyboard_pass_through",
        Chosen("vice_keyboard_pass_through", "disabled"),
    ),
];

const PET: Core = Core {
    names: &["vice_xpet"],
    options: |launch, config| {
        set_all(launch, config, COMMON);
        set_all(launch, config, PET_OPTIONS);
    },
    ..USUAL
};

const PET_OPTIONS: &[(&str, Value)] = &[
    ("vice_pet_model", Chosen("pet_model", "8032")),
    ("vice_crop", Auto("vice_zoom_mode", "auto_disable")),
    ("vice_zoom_mode", Fixed("deprecated")),
    ("vice_pet_external_palette", Same("default")),
    (
        "vice_physical_keyboard_pass_through",
        Chosen("vice_keyboard_pass_through", "disabled"),
    ),
];

pub const CORES: &[Core] = &[C64, C64_ACCURATE, SUPER_CPU, C128, VIC_20, PLUS_4, PET];
