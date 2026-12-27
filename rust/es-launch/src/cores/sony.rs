// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The `PlayStation` and the PSP.

use crate::cores::Value::{Chosen, Fixed, Made, Same};
use crate::cores::{enabled, has_multitap, has_no_bezel, is_widened, Core, Driver, Value, USUAL};
use crate::launch::Launch;
use crate::retroarch_config::Config;

fn is_wide(launch: &Launch) -> bool {
    is_widened(launch, "swanstation_widescreen_hack", b"true") && has_no_bezel(launch)
}

fn swanstation_pad<'a>(launch: &Launch<'a>, player: i32) -> Option<&'a [u8]> {
    match player {
        1 => Some(launch.settings.text("swanstation_Controller1", "1")),
        2 => Some(launch.settings.text("swanstation_Controller2", "1")),
        _ => None,
    }
}

const SWANSTATION: Core = Core {
    names: &["swanstation"],
    table: &[
        (
            "swanstation_GPU_Renderer",
            Made(|launch| {
                let settings = &launch.settings;
                match settings.get("gfxbackend") {
                    _ if settings.is_on("gpu_software", false) => b"Software",
                    Some(b"vulkan") => b"Vulkan",
                    Some(b"gl" | b"glcore") => b"OpenGL",
                    _ => b"Auto",
                }
            }),
        ),
        (
            "swanstation_BIOS_PatchFastBoot",
            Chosen("swanstation_PatchFastBoot", "false"),
        ),
        (
            "swanstation_GPU_ResolutionScale",
            Chosen("swanstation_resolution_scale", "1"),
        ),
        (
            "swanstation_GPU_PGXPEnable",
            Chosen("swanstation_pgxp", "true"),
        ),
        (
            "swanstation_GPU_MSAA",
            Chosen("swanstation_antialiasing", "1"),
        ),
        (
            "swanstation_GPU_TextureFilter",
            Chosen("swanstation_texture_filtering", "Nearest"),
        ),
        (
            "swanstation_GPU_WidescreenHack",
            Made(|launch| if is_wide(launch) { b"true" } else { b"false" }),
        ),
        (
            "swanstation_Display_AspectRatio",
            Made(|launch| if is_wide(launch) { b"16:9" } else { b"4:3" }),
        ),
        (
            "swanstation_Display_CropMode",
            Chosen("swanstation_CropMode", "Overscan"),
        ),
        ("swanstation_Controller_ShowCrosshair", Same("false")),
    ],
    // the analog pads
    stick: |launch, player, usual| match swanstation_pad(launch, player) {
        Some(b"261" | b"517") => "1",
        Some(_) => "0",
        None => usual,
    },
    device: swanstation_pad,
    ..USUAL
};

/// The stick is only the directional pad for the pad that does not have one
fn stick(device: Option<&[u8]>, usual: &'static str) -> &'static str {
    match device {
        Some(b"1") => "1",
        Some(_) => "0",
        None => usual,
    }
}

fn beetle_pad<'a>(launch: &Launch<'a>, player: i32) -> Option<&'a [u8]> {
    match player {
        1 => launch.settings.get("beetle_psx_hw_Controller1"),
        2 => launch.settings.get("beetle_psx_hw_Controller2"),
        _ => None,
    }
}

/// The options without the start of their name
const BEETLE_OPTIONS: &[(&str, Value)] = &[
    (
        "cpu_freq_scale",
        Chosen("beetle_psx_hw_cpu_freq_scale", "100%"),
    ),
    ("skip_bios", Chosen("beetle_psx_hw_skip_bios", "disabled")),
    (
        "internal_resolution",
        Chosen("beetle_psx_hw_internal_resolution", "1x(native)"),
    ),
    (
        "widescreen_hack",
        Made(|launch| {
            let is_wide = is_widened(launch, "beetle_psx_hw_widescreen_hack", b"enabled");
            enabled(is_wide && has_no_bezel(launch))
        }),
    ),
    (
        "frame_duping",
        Chosen("beetle_psx_hw_frame_duping", "disabled"),
    ),
    (
        "cpu_dynarec",
        Chosen("beetle_psx_hw_cpu_dynarec", "disabled"),
    ),
    (
        "dynarec_invalidate",
        Chosen("beetle_psx_hw_dynarec_invalidate", "full"),
    ),
    ("pgxp_mode", Chosen("beetle_psx_hw_pgxp_mode", "disabled")),
    ("analog_calibration", Fixed("enabled")),
    (
        "enable_multitap_port1",
        Made(|launch| has_multitap(launch, "multitap_mednafen", 1)),
    ),
    (
        "enable_multitap_port2",
        Made(|launch| has_multitap(launch, "multitap_mednafen", 2)),
    ),
];

// with the graphics card, and without it
const BEETLE_PSX: Core = Core {
    names: &["mednafen_psx_hw", "mednafen_psx"],
    options: |launch, config| {
        for option in BEETLE_OPTIONS {
            // the two cores have the same options, with another name
            set_named(launch, config, "beetle_psx_hw_", option);
            set_named(launch, config, "beetle_psx_", option);
        }
    },
    stick: |launch, player, usual| stick(beetle_pad(launch, player), usual),
    device: beetle_pad,
    ..USUAL
};

fn set_named(launch: &Launch, config: &mut Config, start: &str, (key, value): &(&str, Value)) {
    config.set(
        format!("{start}{key}"),
        value.text(launch, key).unwrap_or_default(),
    );
}

fn rearmed_pad<'a>(launch: &Launch<'a>, player: i32) -> Option<&'a [u8]> {
    match player {
        1 => launch.settings.get("controller1_pcsx"),
        2 => launch.settings.get("controller2_pcsx"),
        _ => None,
    }
}

const PCSX_REARMED: Core = Core {
    names: &["pcsx_rearmed"],
    options: |launch, config| {
        crate::cores::set_all(launch, config, REARMED_START);
        match launch.settings.text("frameskip_pcsx", "0") {
            b"0" => config.set("pcsx_rearmed_frameskip_type", "disabled"),
            count => {
                config.set("pcsx_rearmed_frameskip_type", "fixed_interval");
                config.set("pcsx_rearmed_frameskip_interval", count);
            }
        }
        crate::cores::set_all(launch, config, REARMED_END);
    },
    stick: |launch, player, usual| stick(rearmed_pad(launch, player), usual),
    device: rearmed_pad,
    ..USUAL
};

const REARMED_START: &[(&str, Value)] = &[
    ("pcsx_rearmed_show_input_settings", Fixed("enabled")),
    ("pcsx_rearmed_vibration", Fixed("enabled")),
    (
        "pcsx_rearmed_show_bios_bootlogo",
        Chosen("show_bios_bootlogo", "disabled"),
    ),
];

const REARMED_END: &[(&str, Value)] = &[
    (
        "pcsx_rearmed_neon_enhancement_enable",
        Made(|launch| {
            // a better picture, on a Raspberry Pi
            let choice = launch.settings.text("neon_enhancement", "");
            enabled(matches!(choice, b"enabled" | b"enabled_with_speedhack"))
        }),
    ),
    (
        "pcsx_rearmed_neon_enhancement_no_main",
        Made(|launch| {
            let choice = launch.settings.text("neon_enhancement", "");
            enabled(choice == b"enabled_with_speedhack")
        }),
    ),
    ("pcsx_rearmed_multitap", Same("disabled")),
    ("pcsx_rearmed_crosshair1", Same("disabled")),
    ("pcsx_rearmed_crosshair2", Same("disabled")),
];

const PPSSPP: Core = Core {
    names: &["ppsspp"],
    table: &[(
        "ppsspp_internal_resolution",
        Chosen("ppsspp_resolution", "480x272"),
    )],
    driver: Driver::Gl,
    ..USUAL
};

pub const CORES: &[Core] = &[SWANSTATION, BEETLE_PSX, PCSX_REARMED, PPSSPP];
