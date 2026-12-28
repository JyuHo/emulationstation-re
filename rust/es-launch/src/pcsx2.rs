// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-pcsx2, Copyright (c) 2026 The Batocera Team.

//! `PCSX2`, for the `PlayStation` 2. All its files are in `$XDG_CONFIG_HOME/PCSX2`. Its BIOS is in the folder "ps2" of
//! those of ES, as in Batocera, or directly there.

use crate::config::Value::{self, Chosen, Fixed, Switch};
use crate::config::{load, section};
use crate::files::{list, name, parent, write};
use crate::launch::{bytes, path, Command, Error, Launch, Reason, CATALOG_OR_PACKAGE};
use crate::pcsx2_pads;
use crate::program;
use es_utils::ini::Ini;
use std::path::{Path, PathBuf};
use std::{fs, io};

const INTERFACE: &[(&str, Value)] = &[
    ("SettingsVersion", Fixed("1")),
    ("SetupWizardIncomplete", Fixed("false")),
    ("InhibitScreensaver", Fixed("true")),
    ("ConfirmShutdown", Fixed("false")),
    ("StartPaused", Fixed("false")),
    ("PauseOnFocusLoss", Fixed("false")),
    ("StartFullscreen", Fixed("true")),
    ("HideMouseCursor", Fixed("true")),
    ("RenderToSeparateWindow", Fixed("false")),
    ("HideMainWindowWhenRunning", Fixed("true")),
    ("DoubleClickTogglesFullscreen", Fixed("false")),
];

const CORE: &[(&str, Value)] = &[
    ("EnableCheats", Chosen("pcsx2_cheats", "false")),
    (
        "EnableWideScreenPatches",
        Chosen("pcsx2_EnableWideScreenPatches", "false"),
    ),
    (
        "EnableNoInterlacingPatches",
        Chosen("pcsx2_interlacing_patches", "false"),
    ),
    ("AutoIncrementSlot", Switch("incrementalsavestates", true)),
    ("SaveStateOnShutdown", Switch("autosave", false)),
];

const SPEED: &[(&str, Value)] = &[
    ("vuThread", Switch("pcsx2_vuthread", false)),
    ("EECycleRate", Chosen("pcsx2_eecyclerate", "0")),
];

const ACHIEVEMENTS: &[(&str, Value)] = &[
    ("Enabled", Fixed("true")),
    ("Username", Chosen("retroachievements.username", "")),
    ("Token", Chosen("retroachievements.token", "")),
    ("ChallengeMode", Switch("retroachievements.hardcore", false)),
    (
        "Overlays",
        Switch("retroachievements.challenge_indicators", false),
    ),
    (
        "LeaderboardNotifications",
        Switch("retroachievements.leaderboards", false),
    ),
    (
        "LBOverlays",
        Switch("retroachievements.leaderboards", false),
    ),
    ("EncoreMode", Switch("retroachievements.encore", false)),
    (
        "UnofficialTestMode",
        Switch("retroachievements.unofficial", false),
    ),
];

/// The number of the renderer: -1 to choose by itself, 12 for OpenGL, 13 without the graphics card, 14 for Vulkan
const VIDEO: &[(&str, Value)] = &[
    ("Renderer", Chosen("pcsx2_gfxbackend", "-1")),
    ("AspectRatio", Chosen("pcsx2_ratio", "Auto 4:3/3:2")),
    ("VsyncEnable", Chosen("pcsx2_vsync", "0")),
    ("upscale_multiplier", Chosen("pcsx2_resolution", "1")),
    ("fxaa", Chosen("pcsx2_fxaa", "false")),
    ("FMVAspectRatioSwitch", Chosen("pcsx2_fmv_ratio", "Off")),
];

const FILTERS: &[(&str, Value)] = &[
    ("TriFilter", Chosen("pcsx2_trilinear_filtering", "-1")),
    ("MaxAnisotropy", Chosen("pcsx2_anisotropic_filtering", "0")),
    ("dithering_ps2", Chosen("pcsx2_dithering", "2")),
    ("texture_preloading", Chosen("pcsx2_texture_loading", "2")),
    ("deinterlace_mode", Chosen("pcsx2_deinterlacing", "0")),
    ("pcrtc_antiblur", Chosen("pcsx2_blur", "true")),
    ("IntegerScaling", Chosen("pcsx2_scaling", "false")),
    ("accurate_blending_unit", Chosen("pcsx2_blending", "1")),
    ("filter", Chosen("pcsx2_texture_filtering", "2")),
    (
        "linear_present_mode",
        Chosen("pcsx2_bilinear_filtering", "1"),
    ),
    (
        "LoadTextureReplacements",
        Chosen("pcsx2_texture_replacements", "false"),
    ),
];

/// A dump has 4 to 8 megabytes: the other files of the folder are not one
fn is_bios(file: &Path) -> bool {
    const MEGABYTE: u64 = 1024 * 1024;
    let data = file.metadata().ok().filter(fs::Metadata::is_file);
    data.is_some_and(|data| (4 * MEGABYTE..=8 * MEGABYTE).contains(&data.len()))
}

/// The BIOS that the player already uses, or the first one by name: always the same
fn find_bios(folder: &Path, used: &[u8]) -> Option<PathBuf> {
    let used = (!used.is_empty()).then(|| folder.join(path(used)));
    used.filter(|file| is_bios(file))
        .or_else(|| list(folder).filter(|file| is_bios(file)).min())
}

fn configure(launch: &Launch, ini: &mut Ini) -> Result<(), Error> {
    let (settings, paths) = (&launch.settings, &launch.paths);
    section(ini, "UI")
        .set_all(settings, INTERFACE)
        .remove("MainWindowGeometry")
        .remove("MainWindowState")
        .remove("DisplayWindowGeometry");
    // ES updates the emulators
    section(ini, "AutoUpdater").set("CheckAtStartup", "false");

    let used = ini.get(b"Filenames", b"BIOS").unwrap_or_default().to_vec();
    let usual = paths.bios.join("ps2");
    let folders = [&usual, paths.bios];
    let mut found = folders
        .iter()
        .filter_map(|folder| Some((folder, find_bios(folder, &used)?)));
    let (folder, bios) = found.next().ok_or_else(|| {
        let message = [b"No PlayStation 2 BIOS found in ", bytes(&usual), b"."];
        Error::new(Reason::Other, message.concat())
    })?;
    let saves = paths.saves.join("ps2/pcsx2");
    section(ini, "Folders")
        .remove("SaveStates") // an old name
        .set("Bios", bytes(folder))
        .set("Snapshots", bytes(paths.screenshots))
        .set("Savestates", bytes(&saves.join("sstates")))
        .set("MemoryCards", bytes(&saves))
        .set("Cache", bytes(&paths.cache.join("pcsx2")))
        .set("Videos", bytes(&saves.join("videos")));
    section(ini, "Filenames").set("BIOS", name(&bios));

    // the introduction of the console is only there with a full start
    let is_fast = match settings.get("fullboot") {
        Some(_) => !settings.is_on("fullboot", false),
        None => settings.is_on("pcsx2_fastboot", true),
    };
    section(ini, "EmuCore")
        .set_on("EnableDiscordPresence", false)
        .set_on("EnableFastBoot", is_fast)
        .set_all(settings, CORE);
    section(ini, "EmuCore/Speedhacks").set_all(settings, SPEED);
    let mut achievements = section(ini, "Achievements");
    if settings.is_on("retroachievements", false) {
        achievements.set_all(settings, ACHIEVEMENTS);
    } else {
        achievements.set("Enabled", "false");
    }
    achievements
        .set_on("Notifications", true)
        .set_on("SoundEffects", true);
    configure_video(launch, ini);
    section(ini, "GameList").set("RecursivePaths", bytes(parent(launch.rom)));
    pcsx2_pads::configure(launch, ini);
    Ok(())
}

fn configure_video(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    let has_mipmaps = settings.text("pcsx2_mipmapping", "") != b"0";
    let messages = match settings.get("pcsx2_osd_messages") {
        Some(b"false") => b"0",
        _ => settings.text("pcsx2_osd_messages_position", "2"),
    };
    let is_cropped = settings.is_on("pcsx2_crop_overscan", false);
    let crop = if is_cropped { "3" } else { "0" };
    section(ini, "EmuCore/GS")
        .set_all(settings, VIDEO)
        .set_on("mipmap", has_mipmaps)
        .set_on("hw_mipmap", has_mipmaps)
        .set_all(settings, FILTERS)
        .set("OsdMessagesPos", messages)
        .set(
            "OsdPerformancePos",
            settings.text("pcsx2_osd_performance_position", "0"),
        )
        .set("CropLeft", crop)
        .set("CropTop", crop)
        .set("CropRight", crop)
        .set("CropBottom", crop)
        .set("TVShader", settings.text("pcsx2_shaderset", "0"));
}

fn write_files(launch: &Launch, file: &Path, ini: &Ini) -> io::Result<()> {
    let paths = &launch.paths;
    fs::create_dir_all(paths.saves.join("ps2/pcsx2/sstates"))?;
    fs::create_dir_all(paths.screenshots)?;
    fs::create_dir_all(paths.cache.join("pcsx2"))?;
    write(file, &ini.to_text())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("PCSX2")?;
    let paths = &launch.paths;
    let home = &paths.configs.join("pcsx2");
    let saves = &paths.saves.join("ps2");
    let shared = [
        home,
        saves,
        paths.bios,
        paths.screenshots,
        paths.cache,
        parent(launch.rom),
    ];
    let mut command = program::command(launch, "pcsx2", &["pcsx2-qt", "pcsx2"], &shared)
        .ok_or_else(|| Error::missing("PCSX2", CATALOG_OR_PACKAGE))?;
    let data = program::settings_folder(&command, home.join("PCSX2"), "");
    let file = data.join("inis/PCSX2.ini");
    let mut ini = load(&file);
    configure(launch, &mut ini)?;
    let written = write_files(launch, &file, &ini).and_then(|()| program::make_portable(&data));
    written.map_err(|error| Error::cannot_write("PCSX2", &error))?;

    command.add(["-nogui", "-fullscreen"]);
    if !launch.state.file.as_os_str().is_empty() {
        command.add([b"-statefile", bytes(launch.state.file)]);
    }
    command.add([b"--", bytes(launch.rom)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.overlay = launch
        .bezel()
        .map_or(Vec::new(), |file| bytes(&file).into());
    Ok(command)
}
