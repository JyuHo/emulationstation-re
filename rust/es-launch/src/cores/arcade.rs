// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

//! The arcade machines, the Neo Geo, and the consoles of NEC and Bandai.

use crate::cores::Value::{Chosen, Fixed, Made, Same, Switch};
use crate::cores::{set_all, Core, Value, USUAL};
use crate::files::split_name;
use crate::launch::Launch;
use crate::retroarch_config::Config;

/// The machines have no Select: it puts a coin
pub fn set_coin(_: &Launch, config: &mut Config) {
    config.set("input_player1_select", "num5");
}

const FBNEO: Core = Core {
    names: &["fbneo"],
    table: &[
        ("fbneo-diagnostic-input", Fixed("Start + L + R")),
        ("fbneo-allow-patched-romsets", Fixed("disabled")),
        ("fbneo-cpu-speed-adjust", Same("100%")),
        ("fbneo-frameskip-type", Made(|launch| frame_skip(launch))),
        ("fbneo-fixed-frameskip", Chosen("fbneo-frameskip", "0")),
    ],
    options: set_fbneo,
    config: set_coin,
    arguments: |launch| match launch.system_name {
        b"neogeocd" => &["--subsystem", "neocd"],
        _ => &[],
    },
    ..USUAL
};

fn frame_skip(launch: &Launch) -> &'static [u8] {
    match launch.settings.text("fbneo-frameskip", "0") {
        b"0" => b"disabled",
        _ => b"Fixed",
    }
}

fn set_fbneo(launch: &Launch, config: &mut Config) {
    // the games that can use a light gun get the joystick
    let game = split_name(launch.rom).0;
    let switch = |name: &[u8]| [b"fbneo-dipswitch-", game, name].concat();
    config.set(switch(b"-Controls"), "Joystick");
    if launch.system_name != b"neogeo" {
        return;
    }
    // the "Universe" BIOS, unless the player chose a console or a region
    let bios = match launch.settings.text("fbneo-neogeo-mode-switch", "") {
        b"MVS Asia/Europe" => Some("MVS Asia/Europe ver. 5 (1 slot)"),
        b"MVS USA" => Some("MVS USA ver. 5 (2 slot)"),
        b"MVS Japan" => Some("MVS Japan ver. 5 (? slot)"),
        b"AES World" | b"AES Asia" => Some("AES World"),
        b"AES Japan" => Some("AES Japan"),
        _ => None,
    };
    let mode = if bios.is_some() {
        "DIPSWITCH"
    } else {
        "UNIBIOS"
    };
    config.set("fbneo-neogeo-mode", mode);
    if let Some(bios) = bios {
        config.set(switch(b"-BIOS"), bios);
    }
    let cards: &[(&str, Value)] = &[("fbneo-memcard-mode", Same("per-game"))];
    set_all(launch, config, cards);
}

const MAME_2003_PLUS: Core = Core {
    names: &["mame078plus", "mame2003_plus"],
    table: &[
        ("mame2003-plus_skip_disclaimer", Fixed("enabled")),
        ("mame2003-plus_skip_warnings", Fixed("enabled")),
        ("mame2003-plus_frameskip", Same("disabled")),
        ("mame2003-plus_vector_resolution", Same("1024x768")),
        ("mame2003-plus_input_interface", Same("retropad")),
        ("mame2003-plus_tate_mode", Same("disabled")),
        ("mame2003-plus_neogeo_bios", Same("unibios33")),
        ("mame2003-plus_xy_device", Fixed("mouse")),
    ],
    config: set_coin,
    ..USUAL
};

const NEO_CD: Core = Core {
    names: &["neocd"],
    table: &[
        ("neocd_region", Same("Japan")),
        ("neocd_bios", Same("neocd_z.rom (CDZ)")),
        (
            "neocd_per_content_saves",
            Switch("neocd_per_content_saves", true, ["On", "Off"]),
        ),
    ],
    ..USUAL
};

fn pc_engine_pad<'a>(launch: &Launch<'a>, player: i32) -> Option<&'a [u8]> {
    (player == 1).then(|| launch.settings.text("controller1_pce", "1"))
}

const PC_ENGINE: Core = Core {
    names: &["pce", "mednafen_pce"],
    table: &[("pce_nospritelimit", Same("enabled"))],
    device: pc_engine_pad,
    ..USUAL
};

const PC_ENGINE_FAST: Core = Core {
    names: &["pce_fast", "mednafen_pce_fast"],
    table: &[(
        "pce_fast_nospritelimit",
        Chosen("pce_nospritelimit", "enabled"),
    )],
    device: pc_engine_pad,
    ..USUAL
};

const SUPERGRAFX: Core = Core {
    names: &["mednafen_supergrafx"],
    table: &[("sgx_nospritelimit", Same("enabled"))],
    ..USUAL
};

const ROTATION: &[(&str, Value)] = &[("wswan_rotate_display", Same("manual"))];

const WONDERSWAN: Core = Core {
    names: &["mednafen_wswan"],
    table: ROTATION,
    config: |launch, config| set_all(launch, config, ROTATION),
    ..USUAL
};

pub const CORES: &[Core] = &[
    FBNEO,
    MAME_2003_PLUS,
    NEO_CD,
    PC_ENGINE,
    PC_ENGINE_FAST,
    SUPERGRAFX,
    WONDERSWAN,
];
