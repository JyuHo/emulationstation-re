// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The consoles of Sega: the Mega Drive and those before it, the Saturn, and the Dreamcast with the arcade machines that
//! are made of it.

use crate::cores::arcade::set_coin;
use crate::cores::Value::{Auto, Chosen, Fixed, Made, Same};
use crate::cores::{
    enabled, has_multitap, is_known, is_widened, move_buttons, set_shape, Buttons, Core, Driver,
    Value, USUAL,
};
use crate::launch::{Launch, Pad};
use crate::retroarch_config::Config;

/// The pads that have the shape of the one of the Mega Drive
const GUIDS: &[&[u8]] = &[
    b"05000000c82d00005106000000010000",
    b"03000000c82d00000650000011010000",
    b"050000005e0400008e02000030110000",
    b"03000000c82d00000150000011010000",
    b"05000000c82d00000151000000010000",
    b"0500000049190000020400001b010000",
];
const NAMES: &[&[u8]] = &[
    b"8BitDo M30 gamepad",
    b"8Bitdo  8BitDo M30 gamepad",
    b"8BitDo M30 Modkit",
    b"8Bitdo  8BitDo M30 Modkit",
    b"Retro Bit Bluetooth Controller",
];

/// The place of the six buttons on these pads: A, B and C are below, X, Y and Z above
const SHAPE: &[(&str, &str)] = &[
    ("btn_a", "0"),
    ("btn_b", "1"),
    ("btn_x", "9"),
    ("btn_y", "10"),
    ("btn_l", "11"),
    ("btn_r", "8"),
];

/// The options that give this shape to the pad of a player, for each core
const GENESIS_PADS: [&str; 4] = [
    "gx_controller1_mapping",
    "gx_controller2_mapping",
    "gx_controller3_mapping",
    "gx_controller4_mapping",
];
const PICO_PADS: [&str; 4] = [
    "pd_controller1_mapping",
    "pd_controller2_mapping",
    "pd_controller3_mapping",
    "pd_controller4_mapping",
];

fn set_pads(launch: &Launch, config: &mut Config, options: &[&str; 4]) {
    let has_shape = |pad: &Pad| (1..=4).contains(&pad.player) && is_known(pad, GUIDS, NAMES);
    set_shape(config, launch, options, has_shape, SHAPE);
}

const GENESIS_OPTIONS: &[(&str, Value)] = &[
    ("genesis_plus_gx_system_bram", Fixed("per game")),
    (
        "genesis_plus_gx_region_detect",
        Chosen("gpgx_region", "auto"),
    ),
    (
        "genesis_plus_gx_no_sprite_limit",
        Chosen("gpgx_no_sprite_limit", "disabled"),
    ),
    (
        "genesis_plus_gx_blargg_ntsc_filter",
        Made(|launch| match launch.system_name {
            b"megadrive" | b"genesis" => launch.settings.text("gpgx_blargg_filter_md", "disabled"),
            b"mastersystem" => launch.settings.text("gpgx_blargg_filter_ms", "disabled"),
            _ => b"disabled",
        }),
    ),
    (
        "genesis_plus_gx_gun_cursor",
        Made(|launch| match launch.system_name {
            b"megadrive" | b"genesis" => launch.settings.text("gun_cursor_md", "disabled"),
            b"mastersystem" => launch.settings.text("gun_cursor_ms", "disabled"),
            _ => b"disabled",
        }),
    ),
    ("genesis_plus_gx_ym2612", Chosen("gpgx_fm", "mame (ym2612)")),
    ("genesis_plus_gx_ym2413", Auto("ym2413", "automatic")),
    (
        "genesis_plus_gx_lcd_filter",
        Chosen("lcd_filter", "disabled"),
    ),
    ("genesis_plus_gx_gg_extra", Chosen("gg_extra", "disabled")),
    (
        "genesis_plus_gx_add_on",
        Made(|launch| {
            let is_msu = launch.system_name == b"megadrive-msu";
            launch.settings.text(
                "gpgx_cd_add_on",
                if is_msu { "sega/mega cd" } else { "auto" },
            )
        }),
    ),
    (
        "genesis_plus_gx_cdda_volume",
        Made(|launch| {
            let is_msu = launch.system_name == b"megadrive-msu";
            launch
                .settings
                .text("gpgx_cdda_volume", if is_msu { "70" } else { "100" })
        }),
    ),
];

/// The pad with six buttons
fn mega_drive_pad<'a>(launch: &Launch<'a>, player: i32) -> Option<&'a [u8]> {
    let is_mega_drive = matches!(launch.system_name, b"megadrive" | b"genesis");
    match player {
        1 if is_mega_drive => Some(launch.settings.text("controller1_md", "513")),
        2 if is_mega_drive => Some(launch.settings.text("controller2_md", "513")),
        _ => None,
    }
}

const GENESIS_PLUS_GX: Core = Core {
    names: &["genesisplusgx", "genesis_plus_gx"],
    table: GENESIS_OPTIONS,
    config: |launch, config| set_pads(launch, config, &GENESIS_PADS),
    device: |launch, player| match (launch.system_name, player) {
        (b"mastersystem", 1) => Some(launch.settings.text("controller1_ms", "769")),
        (b"mastersystem", 2) => Some(launch.settings.text("controller2_ms", "769")),
        _ => mega_drive_pad(launch, player),
    },
    ..USUAL
};

// it does not have the pads of the Master System
const GENESIS_PLUS_GX_EXPANDED: Core = Core {
    names: &["genesisplusgx-expanded", "genesis_plus_gx_expanded"],
    table: GENESIS_OPTIONS,
    config: |launch, config| set_pads(launch, config, &GENESIS_PADS),
    device: mega_drive_pad,
    ..USUAL
};

const PICO_DRIVE: Core = Core {
    names: &["picodrive"],
    table: &[
        ("picodrive_sprlim", Same("enabled")),
        ("picodrive_renderer", Same("accurate")),
        (
            "picodrive_input1",
            Chosen("picodrive_controller1", "6 button pad"),
        ),
        (
            "picodrive_input2",
            Chosen("picodrive_controller2", "6 button pad"),
        ),
        (
            "picodrive_ramcart",
            Made(|launch| {
                // some games of the Mega CD save on this cartridge
                enabled(matches!(launch.system_name, b"megacd" | b"segacd"))
            }),
        ),
    ],
    config: |launch, config| set_pads(launch, config, &PICO_PADS),
    can_rewind: |launch| launch.system_name != b"sega32x",
    ..USUAL
};

/// The cores of the Saturn share the options of the pads, but the "3D" pad has a number for each of them
fn saturn_pad<'a>(
    launch: &Launch<'a>,
    player: i32,
    numbers: [&'static [u8]; 2],
) -> Option<&'a [u8]> {
    let option = match player {
        _ if launch.system_name != b"saturn" => return None,
        1 => "controller1_saturn",
        2 => "controller2_saturn",
        _ => return None,
    };
    let [other, own] = numbers;
    let device = launch.settings.text(option, "1");
    Some(if device == other { own } else { device })
}

const BEETLE_SATURN: Core = Core {
    names: &["beetle-saturn", "mednafen_saturn"],
    table: &[
        (
            "beetle_saturn_virtuagun_crosshair",
            Chosen("beetle-saturn_crosshair", "Off"),
        ),
        ("beetle_saturn_analog_stick_deadzone", Fixed("15%")),
    ],
    device: |launch, player| saturn_pad(launch, player, [b"5", b"261"]),
    ..USUAL
};

// it has its shoulders the other way round, and only the compatibility driver
const YABA_SANSHIRO: Core = Core {
    names: &["yabasanshiro"],
    table: &[
        (
            "yabasanshiro_resolution_mode",
            Chosen("resolution_mode", "original"),
        ),
        (
            "yabasanshiro_rbg_resolution_mode",
            Chosen("yabasanshiro_rbg_resolution", "original"),
        ),
        (
            "yabasanshiro_multitap_port1",
            Made(|launch| has_multitap(launch, "multitap_yabasanshiro", 1)),
        ),
        (
            "yabasanshiro_multitap_port2",
            Made(|launch| has_multitap(launch, "multitap_yabasanshiro", 2)),
        ),
        (
            "yabasanshiro_system_language",
            Chosen("yabasanshiro_language", "english"),
        ),
    ],
    buttons: |_, buttons, _| move_buttons(buttons, &[("pageup", "r"), ("pagedown", "l")]),
    driver: Driver::Gl,
    device: |launch, player| saturn_pad(launch, player, [b"261", b"5"]),
    ..USUAL
};

const KRONOS: Core = Core {
    names: &["kronos"],
    table: &[
        (
            "kronos_resolution_mode",
            Chosen("kronos_resolution", "original"),
        ),
        ("kronos_meshmode", Same("disabled")),
        ("kronos_bandingmode", Same("disabled")),
        ("kronos_use_beetle_saves", Same("enabled")),
        (
            "kronos_multitap_port1",
            Made(|launch| has_multitap(launch, "kronos_multitap", 1)),
        ),
        (
            "kronos_multitap_port2",
            Made(|launch| has_multitap(launch, "kronos_multitap", 2)),
        ),
        ("kronos_language_id", Same("English")),
    ],
    driver: Driver::GlCore,
    ..USUAL
};

fn is_naomi(launch: &Launch) -> bool {
    matches!(launch.system_name, b"atomiswave" | b"naomi" | b"naomi2")
}

/// The triggers of the Dreamcast are for the races: without them, the pad has these functions on its shoulders
fn set_triggers(launch: &Launch, buttons: &mut Buttons, has_trigger: bool) {
    if launch.system_name == b"dreamcast" && !has_trigger {
        let moved = [
            ("pageup", "l2"),
            ("l2", "l"),
            ("pagedown", "r2"),
            ("r2", "r"),
        ];
        move_buttons(buttons, &moved);
    }
    // the sticks of the machines are the buttons of their owner: service and test
    let option = launch.settings.get("reicast_allow_service_buttons");
    if is_naomi(launch) && option == Some(b"enabled") {
        move_buttons(buttons, &[("l3", "r3"), ("r3", "l3")]);
    }
}

const DREAMCAST_PADS: [&str; 4] = [
    "controller1_dc",
    "controller2_dc",
    "controller3_dc",
    "controller4_dc",
];

fn set_flycast(launch: &Launch, config: &mut Config) {
    if launch.system_name != b"dreamcast" {
        set_coin(launch, config);
    }
    for (option, player) in DREAMCAST_PADS.iter().zip(1..) {
        // this one is a pad with the directions on its left stick
        let (device, mode): (&[u8], _) = match launch.settings.text(option, "1") {
            b"5" => (b"1", "3"),
            device => (device, "0"),
        };
        config.set(format!("input_libretro_device_p{player}"), device);
        config.set(format!("input_player{player}_analog_dpad_mode"), mode);
    }
}

const FLYCAST: Core = Core {
    names: &["flycast"],
    table: &[
        ("reicast_per_content_vmus", Fixed("All VMUs")),
        ("reicast_enable_dsp", Chosen("reicast_dsp", "disabled")),
        ("reicast_threaded_rendering", Fixed("enabled")),
        ("reicast_internal_resolution", Same("640x480")),
        ("reicast_mipmapping", Same("disabled")),
        ("reicast_anisotropic_filtering", Same("off")),
        ("reicast_alpha_sorting", Same("per-triangle (normal)")),
        ("reicast_texupscale", Same("1")),
        ("reicast_frame_skipping", Same("disabled")),
        (
            "reicast_widescreen_cheats",
            Made(|launch| enabled(is_widened(launch, "reicast_widescreen_cheats", b"enabled"))),
        ),
        (
            "reicast_widescreen_hack",
            Made(|launch| enabled(is_widened(launch, "reicast_widescreen_hack", b"enabled"))),
        ),
        ("reicast_language", Same("Default")),
        ("reicast_region", Same("Default")),
        ("reicast_native_depth_interpolation", Same("disabled")),
        (
            "reicast_screen_rotation",
            Made(|launch| {
                let option = match launch.system_name {
                    b"atomiswave" => "screen_rotation_atomiswave",
                    b"naomi" => "screen_rotation_naomi",
                    _ => return b"horizontal",
                };
                launch.settings.text(option, "horizontal")
            }),
        ),
        ("reicast_allow_service_buttons", Same("disabled")),
    ],
    config: set_flycast,
    buttons: set_triggers,
    stick: |_, _, _| "0",
    ..USUAL
};

pub const CORES: &[Core] = &[
    GENESIS_PLUS_GX,
    GENESIS_PLUS_GX_EXPANDED,
    PICO_DRIVE,
    BEETLE_SATURN,
    YABA_SANSHIRO,
    KRONOS,
    FLYCAST,
];
