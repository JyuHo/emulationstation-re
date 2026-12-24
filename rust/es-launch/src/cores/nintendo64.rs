// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The Nintendo 64.

use crate::cores::Value::{Chosen, Fixed, Made, Same};
use crate::cores::{
    has_no_bezel, is_known, is_widened, move_buttons, set_shape, Buttons, Core, USUAL,
};
use crate::launch::{Launch, Pad};
use crate::retroarch_config::Config;

/// The pads of the Switch and those of 8BitDo that have the shape of the pad of the console
const GUIDS: &[&[u8]] = &[
    b"050000007e0500001920000001800000",
    b"05000000c82d00006928000000010000",
    b"030000007e0500001920000011810000",
    b"05000000c82d00001930000001000000",
    b"03000000c82d00001930000011010000",
];
const NAMES: &[&[u8]] = &[
    b"N64 Controller",
    b"Nintendo Co., Ltd. N64 Controller",
    b"8BitDo N64 Modkit",
    b"8BitDo 64 BT",
    b"8BitDo 8BitDo 64 Bluetooth Controller",
];

/// The place of the buttons on these pads: the C ones are X, Y, L2, R2 and Select
const SHAPE: &[(&str, &str)] = &[
    ("btn_a", "1"),
    ("btn_b", "0"),
    ("btn_x", "23"),
    ("btn_y", "21"),
    ("btn_l2", "22"),
    ("btn_r2", "20"),
    ("btn_select", "12"),
];

/// The options that give this shape to the pad of a player, for each core
const NEXT_PADS: [&str; 4] = [
    "mupen64plus-controller1",
    "mupen64plus-controller2",
    "mupen64plus-controller3",
    "mupen64plus-controller4",
];
const PARALLEL_PADS: [&str; 4] = [
    "parallel-n64-controller1",
    "parallel-n64-controller2",
    "parallel-n64-controller3",
    "parallel-n64-controller4",
];

fn set_pads(launch: &Launch, config: &mut Config, options: &[&str; 4]) {
    let has_shape = |pad: &Pad| pad.player <= 4 && is_known(pad, GUIDS, NAMES);
    set_shape(config, launch, options, has_shape, SHAPE);
}

/// Without a right trigger, Z is on the left shoulder: the games need it
fn set_z(launch: &Launch, buttons: &mut Buttons, has_trigger: bool) {
    if launch.system_name == b"n64" && !has_trigger {
        move_buttons(buttons, &[("pageup", "l2"), ("l2", "l")]);
    }
}

/// What is in the pad of a player
fn pak<'a>(launch: &Launch<'a>, option: &str, usual: &'a str) -> &'a [u8] {
    match launch.settings.text(option, usual) {
        b"auto_rumble" => usual.as_bytes(), // ES does not know the games that have it
        pak => pak,
    }
}

const MUPEN64PLUS_NEXT: Core = Core {
    names: &["mupen64plus-next", "mupen64plus_next"],
    table: &[
        ("mupen64plus-ThreadedRenderer", Fixed("True")),
        ("mupen64plus-txHiresEnable", Fixed("True")),
        ("mupen64plus-43screensize", Same("320x240")),
        ("mupen64plus-169screensize", Same("640x360")),
        (
            "mupen64plus-aspect",
            Made(|launch| {
                // it changes the games
                if is_widened(launch, "mupen64plus-aspect", b"16:9 adjusted") {
                    b"16:9 adjusted"
                } else {
                    b"4:3"
                }
            }),
        ),
        ("mupen64plus-BilinearMode", Same("standard")),
        ("mupen64plus-MultiSampling", Same("0")),
        ("mupen64plus-txFilterMode", Same("None")),
        ("mupen64plus-txEnhancementMode", Same("None")),
        (
            "mupen64plus-pak1",
            Made(|launch| pak(launch, "mupen64plus-pak1", "memory")),
        ),
        (
            "mupen64plus-pak2",
            Made(|launch| pak(launch, "mupen64plus-pak2", "none")),
        ),
        (
            "mupen64plus-pak3",
            Made(|launch| pak(launch, "mupen64plus-pak3", "none")),
        ),
        (
            "mupen64plus-pak4",
            Made(|launch| pak(launch, "mupen64plus-pak4", "none")),
        ),
        (
            "mupen64plus-rdp-plugin",
            Chosen("mupen64plus-rdpPlugin", "gliden64"),
        ),
        (
            "mupen64plus-rsp-plugin",
            Chosen("mupen64plus-rspPlugin", "hle"),
        ),
        (
            "mupen64plus-cpucore",
            Chosen("mupen64plus-cpuCore", "dynamic_recompiler"),
        ),
        ("mupen64plus-Framerate", Same("Original")),
        ("mupen64plus-parallel-rdp-upscaling", Same("1x")),
        (
            "mupen64plus-astick-deadzone",
            Chosen("mupen64plus-deadzone", "15"),
        ),
        (
            "mupen64plus-astick-sensitivity",
            Chosen("mupen64plus-sensitivity", "100"),
        ),
    ],
    config: |launch, config| set_pads(launch, config, &NEXT_PADS),
    buttons: set_z,
    stick: |_, _, _| "0",
    ..USUAL
};

const PARALLEL_N64: Core = Core {
    names: &["parallel_n64"],
    table: &[
        (
            "parallel-n64-64dd-hardware",
            Made(|launch| crate::cores::enabled(has_disks(launch))),
        ),
        (
            "parallel-n64-boot-device",
            Made(|launch| {
                if has_disks(launch) {
                    b"64DD IPL"
                } else {
                    b"Default"
                }
            }),
        ),
        (
            "parallel-n64-gfxplugin",
            Made(|launch| {
                let is_vulkan = launch.settings.get("gfxbackend") == Some(b"vulkan");
                let usual = if is_vulkan { "parallel" } else { "gliden64" };
                launch.settings.text("parallel-n64-gfxplugin", usual)
            }),
        ),
        ("parallel-n64-screensize", Same("320x240")),
        ("parallel-n64-upscaling", Same("1x")),
        (
            "parallel-n64-aspectratiohint",
            Made(|launch| {
                let is_wide = is_widened(launch, "parallel-n64-aspectratiohint", b"widescreen");
                if is_wide && has_no_bezel(launch) {
                    b"widescreen"
                } else {
                    b"normal"
                }
            }),
        ),
        ("parallel-n64-filtering", Same("automatic")),
        (
            "parallel-n64-pak1",
            Made(|launch| pak(launch, "parallel-n64-pak1", "memory")),
        ),
        (
            "parallel-n64-pak2",
            Made(|launch| pak(launch, "parallel-n64-pak2", "none")),
        ),
        (
            "parallel-n64-pak3",
            Made(|launch| pak(launch, "parallel-n64-pak3", "none")),
        ),
        (
            "parallel-n64-pak4",
            Made(|launch| pak(launch, "parallel-n64-pak4", "none")),
        ),
        (
            "parallel-n64-astick-deadzone",
            Chosen("parallel-n64-deadzone", "15"),
        ),
        (
            "parallel-n64-astick-sensitivity",
            Chosen("parallel-n64-sensitivity", "100"),
        ),
    ],
    config: |launch, config| set_pads(launch, config, &PARALLEL_PADS),
    buttons: set_z,
    stick: |_, _, _| "0",
    ..USUAL
};

/// The 64DD, that starts from its own program
fn has_disks(launch: &Launch) -> bool {
    launch.system_name == b"n64dd"
}

pub const CORES: &[Core] = &[MUPEN64PLUS_NEXT, PARALLEL_N64];
