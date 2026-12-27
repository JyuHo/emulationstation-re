// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The NES and the Super Nintendo.

use crate::cores::Value::{Auto, Chosen, Fixed, Made, Same};
use crate::cores::{set_all, Core, Value, USUAL};
use crate::launch::Launch;

/// The lines of the picture that a television hid: on the left and on the right, then above and below
fn crop(launch: &Launch, option: &str) -> [&'static [u8]; 2] {
    match launch.settings.text(option, "") {
        b"none" => [b"0", b"0"],
        b"h" => [b"8", b"0"],
        b"both" => [b"8", b"8"],
        _ => [b"0", b"8"],
    }
}

const FCEUMM: Core = Core {
    names: &["fceumm"],
    table: &[
        ("fceumm_zapper_mode", Fixed("mouse")),
        ("fceumm_show_crosshair", Same("disabled")),
        ("fceumm_nospritelimit", Same("enabled")),
        (
            "fceumm_overscan_h_left",
            Made(|launch| crop(launch, "fceumm_cropoverscan")[0]),
        ),
        (
            "fceumm_overscan_h_right",
            Made(|launch| crop(launch, "fceumm_cropoverscan")[0]),
        ),
        (
            "fceumm_overscan_v_top",
            Made(|launch| crop(launch, "fceumm_cropoverscan")[1]),
        ),
        (
            "fceumm_overscan_v_bottom",
            Made(|launch| crop(launch, "fceumm_cropoverscan")[1]),
        ),
        (
            "fceumm_palette",
            Made(
                |launch| match launch.settings.text("fceumm_palette", "default") {
                    b"nintendo-vc" => b"wii-vc",
                    palette => palette,
                },
            ),
        ),
        ("fceumm_ntsc_filter", Same("disabled")),
        ("fceumm_sndquality", Same("Low")),
        ("fceumm_overclocking", Same("disabled")),
    ],
    device: |launch, player| match player {
        1 => Some(launch.settings.text("controller1_nes", "1")),
        2 => Some(launch.settings.text("controller2_nes", "1")),
        _ => None,
    },
    ..USUAL
};

const NESTOPIA: Core = Core {
    names: &["nestopia"],
    table: &[
        ("nestopia_zapper_device", Fixed("mouse")),
        ("nestopia_show_crosshair", Same("disabled")),
        ("nestopia_nospritelimit", Same("enabled")),
        (
            "nestopia_overscan_h_left",
            Made(|launch| crop(launch, "nestopia_cropoverscan")[0]),
        ),
        (
            "nestopia_overscan_h_right",
            Made(|launch| crop(launch, "nestopia_cropoverscan")[0]),
        ),
        (
            "nestopia_overscan_v_top",
            Made(|launch| crop(launch, "nestopia_cropoverscan")[1]),
        ),
        (
            "nestopia_overscan_v_bottom",
            Made(|launch| crop(launch, "nestopia_cropoverscan")[1]),
        ),
        ("nestopia_palette", Same("consumer")),
        ("nestopia_blargg_ntsc_filter", Same("disabled")),
        (
            "nestopia_select_adapter",
            Auto("nestopia_select_adapter", "automatic"),
        ),
    ],
    ..USUAL
};

const SNES9X: Core = Core {
    names: &["snes9x"],
    table: &[
        (
            "snes9x_reduce_sprite_flicker",
            Chosen("reduce_sprite_flicker", "enabled"),
        ),
        (
            "snes9x_overclock_cycles",
            Chosen("reduce_slowdown", "disabled"),
        ),
        (
            "snes9x_overclock_superfx",
            Chosen("overclock_superfx", "100%"),
        ),
        ("snes9x_hires_blend", Chosen("hires_blend", "disabled")),
        ("snes9x_blargg", Chosen("snes9x_blargg_filter", "disabled")),
    ],
    device: |launch, player| {
        // the second port has an adapter for more than two pads
        let has_adapter = launch.pads.len() > 2;
        let second = if has_adapter { "257" } else { "1" };
        match player {
            1 => Some(launch.settings.text("controller1_snes9x", "1")),
            2 => Some(launch.settings.text("controller2_snes9x", second)),
            3 => Some(launch.settings.text("controller3_snes9x", "1")),
            _ => None,
        }
    },
    ..USUAL
};

const BSNES: Core = Core {
    names: &["bsnes"],
    table: &[("bsnes_video_filter", Same("None"))],
    options: |launch, config| {
        if launch.system_name == b"sgb-msu1" {
            set_all(launch, config, SUPER_GAME_BOY);
            set_all(launch, config, &[("bsnes_hide_sgb_border", Same("OFF"))]);
        }
    },
    ..USUAL
};

const SUPER_GAME_BOY: &[(&str, Value)] = &[("bsnes_sgb_bios", Same("SGB1.sfc"))];

/// The "Mode 7" in high definition
const HD_MODE: &[(&str, Value)] = &[
    ("bsnes_mode7_scale", Same("disable")),
    ("bsnes_mode7_supersample", Same("none")),
    ("bsnes_mode7_wsMode", Same("none")),
];

const BSNES_HD: Core = Core {
    names: &["bsnes_hd", "bsnes_hd_beta"],
    options: |launch, config| match launch.system_name {
        b"snes" | b"snes-msu1" => set_all(launch, config, HD_MODE),
        b"sgb-msu1" => set_all(launch, config, SUPER_GAME_BOY),
        _ => {}
    },
    ..USUAL
};

pub const CORES: &[Core] = &[FCEUMM, NESTOPIA, SNES9X, BSNES, BSNES_HD];
