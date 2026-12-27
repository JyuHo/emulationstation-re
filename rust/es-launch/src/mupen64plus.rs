// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_mupen64plus), Copyright (c) 2026 The Batocera Team.

//! `Mupen64Plus`, for the Nintendo 64: its version without a window of its own. The core of ES is its video plugin.
//! An option `mupen64plus.<section>.<key>` of ES sets any key of the configuration.

use crate::config::{section, set_keys};
use crate::files::{parent, write};
use crate::launch::{bytes, Command, Error, Launch, Reason};
use crate::mupen64plus_pads;
use crate::program;
use es_utils::ini::Ini;
use std::path::Path;
use std::{fs, io};

/// The words of its configuration
pub fn on(is_on: bool) -> &'static str {
    if is_on {
        "True"
    } else {
        "False"
    }
}

fn configure(launch: &Launch, home: &Path, saves: &Path, ini: &mut Ini) {
    let settings = &launch.settings;
    let is_on = |key| settings.is_on(key, false);

    // ES closes the game itself
    let mut events = section(ini, "CoreEvents");
    events.set("Version", "1");
    for event in [
        "Stop",
        "Save State",
        "Load State",
        "Screenshot",
        "Increment Slot",
        "Fast Forward",
        "Reset",
        "Pause",
    ] {
        events.set(&format!("Joy Mapping {event}"), "");
    }

    // a section without its version would be dropped
    let is_incremental = settings.is_on("incrementalsavestates", true);
    let mut core = section(ini, "Core");
    core.set("Version", "1.01")
        .set("ScreenshotPath", bytes(launch.paths.screenshots))
        .set("SaveStatePath", bytes(saves))
        .set("SaveSRAMPath", bytes(saves))
        .set("SharedDataPath", bytes(home))
        .set("SaveFilenameFormat", "1000") // states have the name of the game
        .set("DisableExtraMem", on(is_on("mupen64plus_DisableExtraMem")))
        .set("AutoStateSlotIncrement", on(is_incremental));
    if let Some(slot) = launch.state.slot {
        core.set_number("CurrentStateSlot", slot);
    }

    let sizes = match settings.text("mupen64plus_AudioBuffer", "Medium") {
        b"Very High" => ["16384", "4096", "2048"],
        b"High" => ["16384", "2048", "1024"],
        b"Low" => ["4096", "1024", "512"],
        _ => ["8192", "2048", "1024"],
    };
    section(ini, "Audio-SDL")
        .set("AUDIO_SYNC", on(is_on("mupen64plus_AudioSync")))
        .set("PRIMARY_BUFFER_SIZE", sizes[0])
        .set("PRIMARY_BUFFER_TARGET", sizes[1])
        .set("SECONDARY_BUFFER_SIZE", sizes[2]);
    configure_video(launch, ini);

    let has_disk = launch.system_name == b"n64dd";
    let rom = launch.paths.bios.join("64DD_IPL.bin");
    section(ini, "64DD")
        .set("IPL-ROM", if has_disk { bytes(&rom) } else { b"" })
        .set("Disk", "");
    mupen64plus_pads::configure(launch, ini);
    set_keys(ini, settings, "mupen64plus.");
}

/// The options have other names and other numbers in each video plugin
fn configure_video(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    let mut general = section(ini, "Video-General");
    general.set("Version", "1");
    let [width, height] = launch.screen;
    if width > 0 && height > 0 {
        // the screen of ES can be rotated
        general
            .set_number("ScreenWidth", width.max(height))
            .set_number("ScreenHeight", width.min(height));
    }
    general
        .set("Fullscreen", "True")
        .set("VerticalSync", "True");
    section(ini, "Video-Rice").set("Version", "1");
    section(ini, "Video-Glide64mk2").set("Version", "1");

    let ratio = settings.get("mupen64plus_ratio");
    let [glide_ratio, gliden_ratio] = match ratio.or_else(|| settings.get("ratio")) {
        Some(b"16/9") => ["1", "2"],
        Some(b"4/3") => ["0", "1"],
        _ => ["-1", "3"],
    };
    let mipmapping = settings.text("mupen64plus_Mipmapping", "0");
    let filtering = match mipmapping {
        b"1" => "2",
        b"2" | b"3" => "1",
        _ => "-1",
    };
    let anisotropy = settings.text("mupen64plus_Anisotropic", "0");
    let antialiasing = settings.text("mupen64plus_AntiAliasing", "0");
    let has_textures = settings.is_on("mupen64plus_LoadHiResTextures", false);
    let enhancement = settings.text("mupen64plus_TextureEnhancement", "0");
    let has_fps = settings.is_on("showFPS", false);
    // "automatic" can skip five frames
    let frames = settings.text("mupen64plus_frameskip", "0");
    let is_automatic = frames == b"automatic";

    section(ini, "Video-Glide64mk2")
        .set("adjust_aspect", glide_ratio)
        .set("aspect", glide_ratio)
        .set("filtering", filtering)
        .set("wrpAnisotropic", on(anisotropy != b"0"))
        .set("wrpAntiAliasing", antialiasing)
        .set("ghq_hirs", if has_textures { "1" } else { "0" })
        .set("autoframeskip", if is_automatic { "1" } else { "0" })
        .set("maxframeskip", if is_automatic { b"5" } else { frames })
        .set(
            "fb_read_always",
            settings.text("mupen64plus_fb_read_always", "-1"),
        )
        .set("show_fps", if has_fps { "4" } else { "8" });
    section(ini, "Video-GLideN64")
        .set("AspectRatio", gliden_ratio)
        .set("anisotropy", anisotropy)
        .set("MultiSampling", antialiasing)
        // 0 is the resolution of the screen, else it is multiplied from that of the console
        .set(
            "UseNativeResolutionFactor",
            settings.text("mupen64plus_NativeResFactor", "0"),
        )
        .set("txHiresEnable", on(has_textures));
    section(ini, "Video-Rice")
        .set("Mipmapping", mipmapping)
        .set("AnisotropicFiltering", anisotropy)
        .set("MultiSampling", antialiasing)
        .set("LoadHiResTextures", on(has_textures))
        .set("TextureEnhancement", enhancement)
        .set("ShowFPS", on(has_fps));
}

fn write_files(launch: &Launch, home: &Path, saves: &Path) -> io::Result<()> {
    let file = &home.join("mupen64plus.cfg");
    let mut ini = Ini::parse(&fs::read(file).unwrap_or_default());
    configure(launch, home, saves, &mut ini);
    fs::create_dir_all(saves)?;
    fs::create_dir_all(launch.paths.screenshots)?;
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("mupen64plus");
    let saves = &paths.saves.join("n64");
    let shared = [
        home,
        saves,
        paths.bios,
        paths.screenshots,
        parent(launch.rom),
    ];
    let mut command = program::command(launch, "mupen64plus", &["mupen64plus"], &shared)
        .ok_or_else(|| {
            let message = "Mupen64Plus is not installed: install the mupen64plus package of your distribution.";
            Error::new(Reason::EmulatorMissing, message)
        })?;
    write_files(launch, home, saves).map_err(|error| Error::cannot_write("Mupen64Plus", &error))?;

    command.add([b"--configdir", bytes(home), b"--datadir", bytes(home)]);
    if !matches!(launch.core, b"" | b"mupen64plus") {
        command.add(["--gfx"]);
        command.add_joined(&[b"mupen64plus-video-", launch.core]);
    }
    if !launch.state.file.as_os_str().is_empty() {
        command.add([b"--savestate", bytes(launch.state.file)]);
    }
    if let Some(cheats) = launch.settings.get("mupen64plus_cheats") {
        command.add([b"--cheats", cheats]);
    }
    command.add([bytes(launch.rom)]);
    command.is_closed_by_hotkey = true; // its hotkeys are on the keyboard
    Ok(command)
}
