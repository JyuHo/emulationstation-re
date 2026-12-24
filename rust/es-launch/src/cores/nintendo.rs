// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The portable consoles of Nintendo, the Virtual Boy, and the NES with Mesen.

use crate::cores::Value::{Chosen, Fixed, Made, Same, Switch};
use crate::cores::{set_all, Core, Value, USUAL};
use crate::launch::Launch;

const GAMBATTE: Core = Core {
    names: &["gambatte"],
    table: &[
        ("gambatte_gb_bootloader", Chosen("gb_bootloader", "enabled")),
        ("gambatte_mix_frames", Chosen("gb_mix_frames", "disabled")),
    ],
    options: |launch, config| match launch.system_name {
        b"gb" => {
            let [mode, palette] = colors(launch.settings.text("gb_colorization", "GB - DMG"));
            config.set("gambatte_gbc_color_correction", "disabled");
            config.set("gambatte_gb_colorization", mode);
            config.set("gambatte_gb_internal_palette", palette);
        }
        b"gbc" => {
            let correction = launch.settings.text("gbc_color_correction", "disabled");
            config.set("gambatte_gbc_color_correction", correction);
        }
        _ => {}
    },
    ..USUAL
};

/// The way to color the games of the first Game Boy, and the palette
fn colors(choice: &[u8]) -> [&[u8]; 2] {
    let mode: &[u8] = match choice {
        b"GB - Disabled" => b"disabled",
        b"GB - SmartColor" => b"auto",
        b"GBC - Game Specific" => b"GBC",
        b"custom" => b"custom",
        b"none" => b"internal",
        palette => return [b"internal", palette],
    };
    [mode, b"Special 1"]
}

const MGBA: Core = Core {
    names: &["mgba"],
    table: &[
        (
            "mgba_skip_bios",
            Switch("skip_bios_mgba", false, ["ON", "OFF"]),
        ),
        ("mgba_force_gbp", Switch("rumble_gain", true, ["OFF", "ON"])),
    ],
    options: |launch, config| {
        let options: &[(&str, Value)] = match launch.system_name {
            b"gba" => &[
                ("mgba_solar_sensor_level", Chosen("solar_sensor_level", "0")),
                ("mgba_frameskip", Chosen("frameskip_mgba", "0")),
                ("mgba_gb_model", Fixed("Autodetect")),
            ],
            b"sgb" => &[
                ("mgba_gb_model", Fixed("Super Game Boy")),
                (
                    "mgba_sgb_borders",
                    Switch("sgb_borders", true, ["ON", "OFF"]),
                ),
            ],
            _ => &[("mgba_gb_model", Fixed("Autodetect"))],
        };
        set_all(launch, config, options);
    },
    ..USUAL
};

const VBA_M: Core = Core {
    names: &["vba-m", "vbam"],
    options: |launch, config| {
        let system = launch.system_name;
        let options: &[(&str, Value)] = match system {
            b"gb" => &[
                (
                    "vbam_palettes",
                    Made(
                        |launch| match launch.settings.text("palettes", "black and white") {
                            b"weird colors" => b"wierd colors", // as the core writes it
                            palette => palette,
                        },
                    ),
                ),
                ("vbam_lcdfilter", Chosen("gbcoloroption_gb", "disabled")),
            ],
            b"gbc" => &[("vbam_lcdfilter", Chosen("gbcoloroption_gbc", "disabled"))],
            b"gba" => &[
                ("vbam_solarsensor", Chosen("solarsensor", "0")),
                ("vbam_gyro_sensitivity", Chosen("gyro_sensitivity", "10")),
                ("vbam_tilt_sensitivity", Chosen("tilt_sensitivity", "10")),
            ],
            _ => return,
        };
        // the core does not find the right one by itself
        config.set("vbam_gbHardware", system);
        set_all(launch, config, options);
    },
    ..USUAL
};

// its name is also "melonDS DS"
const MELON_DS_DS: Core = Core {
    names: &["melondsds"],
    table: &[
        (
            "melonds_console_mode",
            Chosen("melondsds_console_mode", "ds"),
        ),
        (
            "melonds_render_mode",
            Chosen("melondsds_render_mode", "software"),
        ),
        (
            "melonds_opengl_resolution",
            Chosen("melondsds_resolution", "1"),
        ),
        (
            "melonds_opengl_better_polygons",
            Chosen("melondsds_poygon", "disabled"),
        ),
        (
            "melonds_opengl_filtering",
            Chosen("melondsds_filtering", "nearest"),
        ),
        ("melonds_show_cursor", Chosen("melondsds_cursor", "timeout")),
        (
            "melonds_cursor_timeout",
            Chosen("melondsds_cursor_timeout", "3"),
        ),
        ("melonds_touch_mode", Chosen("melondsds_touchmode", "auto")),
        ("melonds_number_of_screen_layouts", Fixed("1")),
        ("melonds_screen_gap", Fixed("0")),
        ("melonds_screen_layout1", Fixed("top-bottom")),
        (
            "melonds_firmware_language",
            Chosen("melondsds_language", "default"),
        ),
        (
            "melonds_firmware_favorite_color",
            Chosen("melondsds_colour", "default"),
        ),
        (
            "melonds_firmware_birth_month",
            Chosen("melondsds_month", "default"),
        ),
        (
            "melonds_firmware_birth_day",
            Chosen("melondsds_day", "default"),
        ),
        (
            "melonds_show_unsupported_features",
            Chosen("melondsds_show_unsupported", "disabled"),
        ),
        (
            "melonds_show_bios_warnings",
            Chosen("melondsds_show_bios", "disabled"),
        ),
        (
            "melonds_show_current_layout",
            Chosen("melondsds_show_layout", "disabled"),
        ),
        (
            "melonds_show_mic_state",
            Chosen("melondsds_show_mic", "disabled"),
        ),
        (
            "melonds_show_camera_state",
            Chosen("melondsds_show_camera", "disabled"),
        ),
        (
            "melonds_show_lid_state",
            Chosen("melondsds_show_lid", "disabled"),
        ),
    ],
    ..USUAL
};

const DESMUME: Core = Core {
    names: &["desmume"],
    table: &[
        ("desmume_pointer_device_r", Fixed("emulated")),
        (
            "desmume_internal_resolution",
            Chosen("internal_resolution_desmume", "256x192"),
        ),
        (
            "desmume_gfx_multisampling",
            Chosen("multisampling", "disabled"),
        ),
        (
            "desmume_gfx_texture_smoothing",
            Chosen("texture_smoothing", "disabled"),
        ),
        (
            "desmume_gfx_texture_scaling",
            Chosen("texture_scaling", "1"),
        ),
        ("desmume_frameskip", Chosen("frameskip_desmume", "0")),
        (
            "desmume_screens_layout",
            Chosen("screens_layout", "top/bottom"),
        ),
    ],
    ..USUAL
};

// the older core of melonDS
const MELON_DS: Core = Core {
    names: &["melonds"],
    table: &[
        ("melonds_console_mode", Same("DS")),
        ("melonds_language", Same("English")),
        ("melonds_use_fw_settings", Same("disabled")),
        ("melonds_threaded_renderer", Fixed("enabled")),
        ("melonds_touch_mode", Same("Joystick")),
        ("melonds_boot_directly", Same("enabled")),
        ("melonds_screen_layout", Made(|launch| screens(launch)[0])),
        ("melonds_hybrid_ratio", Made(|launch| screens(launch)[1])),
    ],
    ..USUAL
};

/// The place of the screens, and the size of the large one: "Hybrid Top-Ratio3" has both
fn screens<'a>(launch: &Launch<'a>) -> [&'a [u8]; 2] {
    let layout = launch.settings.text("melonds_screen_layout", "Top/Bottom");
    let word = b"-Ratio";
    let place = layout.windows(word.len()).position(|part| part == word);
    match place.filter(|_| layout.starts_with(b"Hybrid ")) {
        Some(place) => [&layout[..place], &layout[place + word.len()..]],
        None => [layout, b"2"],
    }
}

const VIRTUAL_BOY: Core = Core {
    names: &["vb", "mednafen_vb"],
    table: &[
        ("vb_color_mode", Chosen("2d_color_mode", "black & red")),
        ("vb_anaglyph_preset", Chosen("3d_color_mode", "disabled")),
    ],
    ..USUAL
};

const POKE_MINI: Core = Core {
    names: &["pokemini"],
    table: &[
        ("pokemini_lcdfilter", Same("dotmatrix")),
        ("pokemini_lcdmode", Same("analog")),
    ],
    ..USUAL
};

const MESEN: Core = Core {
    names: &["mesen"],
    table: &[
        ("mesen_region", Same("Auto")),
        ("mesen_screenrotation", Same("None")),
        ("mesen_ntsc_filter", Same("Disabled")),
        ("mesen_nospritelimit", Same("disabled")),
        ("mesen_palette", Same("Default")),
        ("mesen_hdpacks", Same("enabled")),
        ("mesen_fdsautoinsertdisk", Same("disabled")),
        ("mesen_fdsfastforwardload", Same("disabled")),
        ("mesen_ramstate", Same("All 0s (Default)")),
        ("mesen_overclock", Same("None")),
        ("mesen_overclock_type", Same("Before NMI (Recommended)")),
    ],
    ..USUAL
};

pub const CORES: &[Core] = &[
    GAMBATTE,
    MGBA,
    VBA_M,
    MELON_DS_DS,
    DESMUME,
    MELON_DS,
    VIRTUAL_BOY,
    POKE_MINI,
    MESEN,
];
