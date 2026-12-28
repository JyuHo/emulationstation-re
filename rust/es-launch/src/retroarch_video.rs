// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

//! The picture and the sound of `RetroArch`: the driver, the shape, the shader and the decoration.

use crate::cores::Core;
use crate::files::{parent, split_name, write, At};
use crate::launch::{bytes, Launch};
use crate::retroarch::find_file;
use crate::retroarch_config::{Config, Cutout};
use es_utils::decorations::{child, overlay, Kind, Search};
use std::fs;
use std::path::{Path, PathBuf};

/// The shapes of the picture, in the order of `RetroArch`: it wants their number
const RATIOS: [&str; 25] = [
    "4/3",
    "16/9",
    "16/10",
    "16/15",
    "21/9",
    "1/1",
    "2/1",
    "3/2",
    "3/4",
    "4/1",
    "9/16",
    "5/4",
    "6/5",
    "7/9",
    "8/3",
    "8/7",
    "19/12",
    "19/14",
    "30/17",
    "32/9",
    "config",
    "squarepixel",
    "core",
    "custom",
    "full",
];
/// The shape that the core gives
const OF_CORE: i32 = 22;
/// The one that uses the keys "custom_viewport"
const CUSTOM: i32 = 23;

fn driver<'a>(launch: &Launch<'a>, core: &Core) -> &'a [u8] {
    let chosen = launch.settings.get("gfxbackend");
    chosen.unwrap_or_else(|| core.video_driver(launch).as_bytes())
}

/// The file of the shader that the player chose: the driver "gl" does not use the same ones as the other drivers
pub fn shader(launch: &Launch, core: &Core) -> Option<PathBuf> {
    let name = launch.settings.get("shaderset");
    let name = name.filter(|name| *name != b"none")?;
    let mut extensions = [&b".slangp"[..], b".glslp"];
    if driver(launch, core) == b"gl" {
        extensions.reverse();
    }
    let files = extensions.map(|extension| [name, extension].concat());
    let mut files = files.iter();
    files.find_map(|file| find_file(file, &launch.paths.shaders))
}

pub fn configure(launch: &Launch, core: &Core, config: &mut Config) {
    let settings = &launch.settings;
    config.set("video_driver", driver(launch, core));
    config.set_on("video_fullscreen", true);
    config.set("video_fullscreen_x", "0"); // the size of the desktop
    config.set("video_fullscreen_y", "0");
    config.set("video_viewport_bias_x", "0.500000");
    config.set("video_viewport_bias_y", "0.500000");
    config.set_on("video_black_frame_insertion", false);
    for (key, option) in [
        ("video_smooth", "smooth"),
        ("video_scale_integer", "integerscale"),
        ("video_threaded", "video_threaded"),
        ("vrr_runloop_enable", "vrr_runloop_enable"),
        ("video_frame_delay_auto", "video_frame_delay_auto"),
    ] {
        config.set_on(key, settings.is_on(option, false));
    }
    if let Some(chosen) = settings.get("ratio") {
        let mut ratios = RATIOS.iter().zip(0..);
        let ratio = ratios.find(|(ratio, _)| ratio.as_bytes() == chosen);
        config.set_on("video_aspect_ratio_auto", false);
        config.set_number(
            "aspect_ratio_index",
            ratio.map_or(OF_CORE, |(_, index)| index),
        );
    } else {
        config.remove("aspect_ratio_index");
    }
    set_time(launch, core, config);

    // "none" removes the one that the player chose in RetroArch
    if settings.get("shaderset").is_some() {
        config.set_on("video_shader_enable", shader(launch, core).is_some());
    }
    match settings.get("videofilters") {
        None => config.remove("video_filter"),
        Some(b"none") => config.set("video_filter", ""),
        Some(name) => {
            let file = [name, b".filt"].concat();
            if let Some(file) = find_file(&file, &launch.paths.filters) {
                config.set("video_filter", bytes(&file));
            }
        }
    }
    for key in ["audio_driver", "audio_latency"] {
        if let Some(value) = settings.get(key) {
            config.set(key, value);
        }
    }

    // as the other emulators: it stops at once, without a message, and does not wait when ES is in front
    for (key, is_on) in [
        ("quit_press_twice", false),
        ("pause_nonactive", false),
        ("menu_show_load_content_animation", false),
        ("menu_show_restart_retroarch", false),
        ("load_dummy_on_core_shutdown", false),
        ("builtin_imageviewer_enable", false),
        ("video_font_enable", true),
        ("notification_show_remap_load", false),
    ] {
        config.set_on(key, is_on);
    }
    // they are too large for the screen of a portable console
    let is_known = launch.screen.iter().all(|size| *size > 0);
    let is_small = is_known && launch.screen.iter().any(|size| *size < 480);
    config.set_on("menu_enable_widgets", !is_small);
}

/// To go back in time, and to show the next pictures sooner. Some cores cannot do it.
fn set_time(launch: &Launch, core: &Core, config: &mut Config) {
    let settings = &launch.settings;
    let can_rewind = (core.can_rewind)(launch);
    let frames = if can_rewind {
        settings.number("runahead", 0)
    } else {
        0
    };
    let is_ahead = frames > 0;
    let is_preemptive = is_ahead && settings.is_on("preemptiveframes", false);
    let has_second = is_ahead && settings.is_on("secondinstance", false);
    config.set_on(
        "rewind_enable",
        can_rewind && settings.is_on("rewind", false),
    );
    config.set_on("run_ahead_enabled", is_ahead && !is_preemptive);
    config.set_on("preemptive_frames_enable", is_preemptive);
    config.set_number("run_ahead_frames", frames);
    config.set_on("run_ahead_secondary_instance", has_second);
}

/// The file that `RetroArch` reads to draw the decoration. A picture alone gets one, that fills the screen.
fn overlay_file(launch: &Launch, decoration: &Path) -> Option<PathBuf> {
    if split_name(decoration).1 == b".cfg" {
        return Some(decoration.into());
    }
    let file = launch.paths.configs.at("retroarch/decoration.cfg");
    let text = [
        b"overlays = 1\noverlay0_overlay = \"",
        bytes(decoration),
        b"\"\noverlay0_full_screen = true\noverlay0_descs = 0\n",
    ];
    write(&file, &text.concat()).ok()?;
    Some(file)
}

/// The place of the game in a decoration of Batocera: a `.info` file is next to the picture
fn cutout(decoration: &Path) -> Option<Cutout> {
    let picture = overlay(parent(decoration), split_name(decoration).0, Kind::Image)?;
    let name = [split_name(&picture).0, b".info"].concat();
    let info = child(parent(&picture), &name)?;
    Cutout::parse(&fs::read(info).unwrap_or_default())
}

pub fn set_decoration(launch: &Launch, config: &mut Config) {
    let settings = &launch.settings;
    let search = Search {
        roots: launch.paths.decorations.clone(),
        system: launch.system_name,
        game: split_name(launch.rom).0,
        kind: Kind::Overlay,
    };
    let decoration = search.find(settings.text("bezel", ""), false);
    config.set_on("input_overlay_enable", decoration.is_some());
    let Some(decoration) = decoration else {
        return;
    };
    let Some(file) = overlay_file(launch, &decoration) else {
        config.set_on("input_overlay_enable", false);
        return;
    };
    config.set("input_overlay", bytes(&file));
    config.set("input_overlay_opacity", "1.000000");
    config.set_on("input_overlay_hide_in_menu", true);
    config.set("input_overlay_show_inputs", "0");
    if settings.get("ratio").is_some() {
        return; // the choice of the player
    }

    config.set_on("video_aspect_ratio_auto", false);
    let [width, height] = launch.screen;
    let place = cutout(&decoration).and_then(|cutout| cutout.viewport(width, height));
    // those of The Bezel Project are drawn for the shape that the console has
    let Some(place) = place else {
        config.set_number("aspect_ratio_index", OF_CORE);
        return;
    };
    config.set_number("aspect_ratio_index", CUSTOM);
    config.set_number("custom_viewport_x", place.x);
    config.set_number("custom_viewport_y", place.y);
    config.set_number("custom_viewport_width", place.width);
    config.set_number("custom_viewport_height", place.height);
    // from the corner of the screen, with the old versions of RetroArch and with the new ones
    config.set("video_viewport_bias_x", "0.000000");
    config.set("video_viewport_bias_y", "0.000000");
}
