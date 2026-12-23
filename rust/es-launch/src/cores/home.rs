// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The home computers: PC, MSX and Amiga.

use crate::cores::Value::{Auto, Chosen, Fixed, Made, Same, Switch};
use crate::cores::{set_all, Core, Value, USUAL};
use crate::files::split_name;
use crate::launch::{bytes, path, Launch};
use crate::retroarch_config::Config;
use std::path::PathBuf;

const DOSBOX_PURE: Core = Core {
    names: &["dosbox_pure"],
    table: &[
        ("dosbox_pure_conf", Fixed("inside")),
        ("dosbox_pure_cpu_type", Auto("pure_cpu_type", "automatic")),
        ("dosbox_pure_cpu_core", Auto("pure_cpu_core", "automatic")),
        ("dosbox_pure_cycles", Auto("pure_cycles", "automatic")),
        ("dosbox_pure_machine", Chosen("pure_machine", "svga")),
        ("dosbox_pure_memory_size", Chosen("pure_memory_size", "16")),
        ("dosbox_pure_savestate", Chosen("pure_savestate", "on")),
        (
            "dosbox_pure_keyboard_layout",
            Chosen("pure_keyboard_layout", "us"),
        ),
        (
            "dosbox_pure_auto_mapping",
            Chosen("pure_auto_mapping", "true"),
        ),
        (
            "dosbox_pure_joystick_analog_deadzone",
            Chosen("pure_joystick_analog_deadzone", "15"),
        ),
        (
            "dosbox_pure_joystick_timed",
            Chosen("pure_joystick_timed", "true"),
        ),
        (
            "dosbox_pure_sblaster_type",
            Chosen("pure_sblaster_type", "sb16"),
        ),
        ("dosbox_pure_gus", Chosen("pure_gravis", "false")),
        ("dosbox_pure_midi", Chosen("pure_midi", "disabled")),
        (
            "dosbox_pure_bootos_ramdisk",
            Chosen("pure_bootos_ramdisk", "false"),
        ),
    ],
    config: |launch, config| {
        for (device, player) in [(pc_pad(launch, 1), 1), (pc_pad(launch, 2), 2)] {
            if let Some(device) = device {
                // this one is a directional pad: the other ones read the stick
                let mode = if device == b"3" { "3" } else { "0" };
                config.set(format!("input_player{player}_analog_dpad_mode"), mode);
            }
        }
    },
    device: pc_pad,
    game: dos_game,
    ..USUAL
};

fn pc_pad<'a>(launch: &Launch<'a>, player: i32) -> Option<&'a [u8]> {
    match player {
        1 => launch.settings.get("controller1_dosbox_pure"),
        2 => launch.settings.get("controller2_dosbox_pure"),
        _ => None,
    }
}

/// A game that is a folder starts with the file that has its name, else with `dosbox.bat`
fn dos_game(launch: &Launch) -> PathBuf {
    let rom = launch.rom;
    let (name, extension) = split_name(rom);
    if launch.system_name != b"dos" || !matches!(extension, b".dos" | b".pc") {
        return rom.into();
    }
    let named = rom.join(path(&[name, b".bat"].concat()));
    let usual = rom.join("dosbox.bat");
    if named.exists() {
        // the core cannot start a file with a space
        let has_space = name.contains(&b' ');
        return if has_space { rom.into() } else { named };
    }
    if usual.exists() {
        usual
    } else {
        rom.into()
    }
}

const SCUMMVM: Core = Core {
    names: &["scummvm"],
    table: &[
        ("scummvm_analog_deadzone", Same("15")),
        ("scummvm_gamepad_cursor_speed", Same("1.0")),
    ],
    // an empty file "monkey.scummvm" is for the game "monkey"
    game: |launch| match launch.rom.metadata() {
        Ok(data) if data.is_file() && data.len() == 0 => launch.rom.with_extension(""),
        _ => launch.rom.into(),
    },
    ..USUAL
};

const BLUE_MSX: Core = Core {
    names: &["bluemsx"],
    table: &[
        ("bluemsx_msxtype", Made(|launch| msx(launch))),
        (
            "bluemsx_nospritelimits",
            Switch("bluemsx_nospritelimits", true, ["ON", "OFF"]),
        ),
        (
            "bluemsx_overscan",
            Made(|launch| {
                let is_first = matches!(launch.system_name, b"colecovision" | b"msx1");
                let usual = if is_first { "enabled" } else { "MSX2" };
                launch.settings.text("bluemsx_overscan", usual)
            }),
        ),
    ],
    device: |launch, player| {
        let is_known = matches!(
            launch.system_name,
            b"msx" | b"msx1" | b"msx2" | b"colecovision"
        );
        (is_known && matches!(player, 1 | 2)).then_some(b"1")
    },
    ..USUAL
};

fn msx(launch: &Launch) -> &'static [u8] {
    match launch.system_name {
        b"colecovision" => b"ColecoVision",
        b"msx1" => b"MSX",
        b"msx2" => b"MSX2",
        b"msx2+" => b"MSX2+",
        b"msxturbor" => b"MSXturboR",
        b"spectravideo" => b"SVI - Spectravideo SVI-328",
        _ => b"Auto",
    }
}

// for the Amiga 500, 1200, CD32 and CDTV
const PUAE: Core = Core {
    names: &["puae"],
    options: set_puae,
    config: |launch, config| {
        // the "Kickstart" files
        let folder = launch.paths.bios.join("amiga");
        config.set("system_directory", [bytes(&folder), b"/"].concat());
        // the core only reads the directional pad: the stick is also one
        config.set("input_player1_analog_dpad_mode", "3");
        config.set("input_player2_analog_dpad_mode", "3");
    },
    device: |launch, player| match player {
        1 if is_cd32(launch) => Some(CD32_PAD),
        1 => Some(launch.settings.text("controller1_puae", "1")),
        2 if !is_cd32(launch) => Some(launch.settings.text("controller2_puae", "1")),
        _ => None,
    },
    ..USUAL
};

const CD32_PAD: &[u8] = b"517";

fn is_cd32(launch: &Launch) -> bool {
    launch.system_name == b"amigacd32"
}

/// The keys and the mouse of the Amiga on the buttons. The last value is true for those that a pad of the CD32 keeps:
/// it has the other buttons for the game.
const KEYS: [(&str, &str, bool); 27] = [
    ("puae_mapper_aspect_ratio_toggle", "---", false),
    ("puae_mapper_mouse_toggle", "RETROK_RCTRL", true),
    ("puae_mapper_statusbar", "RETROK_F11", true),
    ("puae_mapper_vkbd", "---", false),
    ("puae_mapper_reset", "---", false),
    ("puae_mapper_crop_toggle", "RETROK_F12", true),
    ("puae_mapper_zoom_mode_toggle", "---", false),
    ("puae_mapper_a", "---", false),
    ("puae_mapper_b", "---", false),
    ("puae_mapper_x", "RETROK_LALT", false),
    ("puae_mapper_y", "RETROK_SPACE", false),
    ("puae_mapper_l", "RETROK_ESCAPE", false),
    ("puae_mapper_l2", "MOUSE_LEFT_BUTTON", true),
    ("puae_mapper_l3", "SWITCH_JOYMOUSE", true),
    ("puae_mapper_ld", "---", false),
    ("puae_mapper_ll", "---", false),
    ("puae_mapper_lr", "---", false),
    ("puae_mapper_lu", "---", false),
    ("puae_mapper_r", "RETROK_F1", false),
    ("puae_mapper_r2", "MOUSE_RIGHT_BUTTON", true),
    ("puae_mapper_r3", "TOGGLE_STATUSBAR", true),
    ("puae_mapper_rd", "---", false),
    ("puae_mapper_rl", "---", false),
    ("puae_mapper_rr", "---", false),
    ("puae_mapper_ru", "---", false),
    ("puae_mapper_select", "TOGGLE_VKBD", false),
    ("puae_mapper_start", "RETROK_RETURN", false),
];

/// Without a choice, "auto" is an Amiga 500 for the floppy disks, and an Amiga 600 for the hard disks
fn amiga(launch: &Launch) -> &'static [u8] {
    match launch.system_name {
        b"amiga1200" => b"A1200",
        b"amigacd32" => b"CD32FR",
        b"amigacdtv" => b"CDTV",
        _ => b"auto",
    }
}

const PUAE_OPTIONS: &[(&str, Value)] = &[
    (
        "puae_model",
        Made(
            |launch| match launch.settings.text("puae_model", "automatic") {
                b"automatic" => amiga(launch),
                model => model,
            },
        ),
    ),
    (
        "puae_cpu_compatibility",
        Chosen("cpu_compatibility", "normal"),
    ),
    ("puae_cpu_throttle", Chosen("cpu_throttle", "0.0")),
    ("puae_cpu_multiplier", Fixed("0")),
];

/// The options of a processor that runs as fast as the real one
const EXACT: &[(&str, Value)] = &[
    ("puae_cpu_throttle", Fixed("0.0")),
    ("puae_cpu_multiplier", Chosen("cpu_multiplier", "0")),
];

const PICTURE: &[(&str, Value)] = &[
    ("puae_video_standard", Chosen("video_standard", "PAL auto")),
    ("puae_video_resolution", Chosen("video_resolution", "hires")),
    ("puae_crop", Auto("zoom_mode", "automatic")),
    ("puae_zoom_mode", Fixed("deprecated")),
    ("puae_gfx_framerate", Chosen("gfx_framerate", "disabled")),
    ("puae_mouse_speed", Chosen("mouse_speed", "200")),
    (
        "puae_retropad_options",
        Made(|launch| {
            let has_jump = launch.system_name != b"amigacdtv";
            let usual = if has_jump { "jump" } else { "disabled" };
            launch.settings.text("pad_options", usual)
        }),
    ),
];

const FLOPPY_DISKS: &[(&str, Value)] = &[
    ("puae_floppy_speed", Same("100")),
    (
        "puae_keyrah_keypad_mappings",
        Chosen("keyrah_mapping", "enabled"),
    ),
    ("puae_use_whdload_prefs", Chosen("whdload", "config")),
    (
        "puae_physical_keyboard_pass_through",
        Chosen("disable_joystick", "disabled"),
    ),
];

const DISCS: &[(&str, Value)] = &[
    ("puae_cd_startup_delayed_insert", Same("disabled")),
    ("puae_cd_speed", Same("100")),
];

fn set_puae(launch: &Launch, config: &mut Config) {
    let settings = &launch.settings;
    let options = ["controller1_puae", "controller2_puae"];
    let mut chosen = options.iter().map(|option| settings.get(option));
    let has_cd32_pad = is_cd32(launch) || chosen.any(|pad| pad == Some(CD32_PAD));
    for (button, key, is_kept) in KEYS {
        let is_free = has_cd32_pad && !is_kept;
        config.set(button, if is_free { "---" } else { key });
    }
    config.set("puae_video_options_display", "enabled");
    set_all(launch, config, PUAE_OPTIONS);
    if settings.get("cpu_compatibility") == Some(b"exact") {
        set_all(launch, config, EXACT);
    }
    set_all(launch, config, PICTURE);
    match launch.system_name {
        b"amiga500" | b"amiga1200" => set_all(launch, config, FLOPPY_DISKS),
        b"amigacd32" | b"amigacdtv" => set_all(launch, config, DISCS),
        _ => {}
    }
    if is_cd32(launch) {
        let pad: &[(&str, Value)] = &[("puae_cd32pad_options", Same("disabled"))];
        set_all(launch, config, pad);
    }
}

pub const CORES: &[Core] = &[DOSBOX_PURE, SCUMMVM, BLUE_MSX, PUAE];
