// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

//! Dolphin, for the `GameCube` and the Wii. Its memory cards, the storage of the Wii and its states are links to the
//! folders of the saves of ES.

use crate::config::Value::{self, Capital, Chosen, Fixed};
use crate::config::{load, section};
use crate::files::{link_folder, parent, write};
use crate::launch::{bytes, Command, Error, Launch, Reason, Settings, CATALOG_OR_PACKAGE};
use crate::{dolphin_pads, dolphin_shaders, dolphin_wiimotes, program};
use es_utils::ini::Ini;
use std::io;
use std::path::Path;

const CORE: &[(&str, Value)] = &[
    ("EnableCheats", Capital("enable_cheats", false)),
    ("FastDiscSpeed", Capital("enable_fastdisc", false)),
    ("CPUThread", Capital("dual_core", true)),
    ("SyncGPU", Capital("gpu_sync", false)),
    ("MMU", Capital("enable_mmu", false)),
];

const ACHIEVEMENTS: &[(&str, Value)] = &[
    ("Enabled", Fixed("True")),
    ("Username", Chosen("retroachievements.username", "")),
    ("ApiToken", Chosen("retroachievements.token", "")),
    (
        "HardcoreEnabled",
        Capital("retroachievements.hardcore", false),
    ),
    ("EncoreEnabled", Capital("retroachievements.encore", false)),
    (
        "ChallengeIndicatorsEnabled",
        Capital("retroachievements.challenge_indicators", false),
    ),
    (
        "LeaderboardTrackerEnabled",
        Capital("retroachievements.leaderboards", false),
    ),
    (
        "UnofficialEnabled",
        Capital("retroachievements.unofficial", false),
    ),
    (
        "ProgressEnabled",
        Capital("retroachievements.verbose", false),
    ),
];

/// They make the games faster. Without them, Dolphin has the best values for each game.
const FASTER_HACKS: [(&str, &str); 7] = [
    ("BBoxEnable", "False"),
    ("DeferEFBCopies", "True"),
    ("EFBEmulateFormatChanges", "False"),
    ("EFBScaledCopy", "True"),
    ("EFBToTextureEnable", "True"),
    ("SkipDuplicateXFBs", "True"),
    ("XFBToTextureEnable", "True"),
];
const FASTER_ENHANCEMENTS: [(&str, &str); 4] = [
    ("ForceTextureFiltering", "2"),
    ("ArbitraryMipmapDetection", "True"),
    ("DisableCopyFilter", "True"),
    ("ForceTrueColor", "True"),
];

fn on(is_on: bool) -> &'static str {
    if is_on {
        "True"
    } else {
        "False"
    }
}

fn gamecube_language(locale: &[u8]) -> &'static str {
    match locale {
        b"de_DE" => "1",
        b"fr_FR" => "2",
        b"es_ES" => "3",
        b"it_IT" => "4",
        b"nl_NL" => "5",
        _ => "0",
    }
}

fn wii_language(locale: &[u8]) -> &'static str {
    match locale {
        b"ja_JP" => "0",
        b"de_DE" => "2",
        b"fr_FR" => "3",
        b"es_ES" => "4",
        b"it_IT" => "5",
        b"nl_NL" => "6",
        b"zh_CN" => "7",
        b"zh_TW" => "8",
        b"ko_KR" => "9",
        _ => "1",
    }
}

fn is_vulkan(settings: &Settings) -> bool {
    let backend = settings.text("gfxbackend", "");
    backend.eq_ignore_ascii_case(b"vulkan")
}

fn configure(launch: &Launch, user: &Path, is_wii: bool, ini: &mut Ini) {
    let settings = &launch.settings;
    let is_on = |key| settings.is_on(key, false);
    let has_achievements = is_on("retroachievements");
    section(ini, "General")
        .remove("AutoIncrementSlot") // an old version of ES wrote it: the hotkeys do it
        .set("ISOPath0", bytes(parent(launch.rom)))
        .set("ISOPaths", "1");
    section(ini, "Analytics").set("PermissionAsked", "True");
    section(ini, "Interface")
        .set("UsePanicHandlers", "False")
        .set("ConfirmStop", "False")
        .set(
            "OnScreenDisplayMessages",
            on(is_on("ShowDpMsg") || has_achievements),
        );
    section(ini, "Display")
        .remove("RenderToMain")
        .set("Fullscreen", "True");

    // the animation of the console needs its program
    let mut regions = ["USA", "EUR", "JAP"].iter();
    let has_ipl = regions.any(|region| user.join("GC").join(region).join("IPL.bin").is_file());
    let has_animation = is_on("dolphin_SkipIPL") && has_ipl;
    let is_emulated = dolphin_wiimotes::is_emulated(launch);
    let backend = if is_vulkan(settings) { "Vulkan" } else { "OGL" };
    let language = settings.text("gamecube_language", gamecube_language(&launch.locale()));
    let mut core = section(ini, "Core");
    core.set_all(settings, CORE)
        .set("SelectedLanguage", language)
        .set("GFXBackend", backend)
        .set("AutoDiscChange", "True")
        .set("SkipIPL", on(!has_animation))
        .set("WiimoteContinuousScanning", on(is_wii && !is_emulated));
    // what is plugged in the console: a pad, or nothing when the pads are remotes of the Wii
    let usual = if is_wii && is_emulated { "0" } else { "6" };
    let start = "dolphin_port_";
    for port in 0..4 {
        let kind = match settings.text(&format!("{start}{}_type", port + 1), usual) {
            b"6a" | b"6b" | b"6c" => b"6",
            kind => kind,
        };
        core.set(&format!("SIDevice{port}"), kind);
    }
    // this sound is not in the fast way to do it
    let has_surround = is_on("dplii");
    core.set("DPL2Decoder", on(has_surround))
        .set("DSPHLE", on(!has_surround));
    section(ini, "DSP")
        .set("Backend", "Cubeb")
        .set("EnableJIT", on(has_surround));
}

fn configure_video(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    let is_on = |key| settings.is_on(key, false);
    let has_textures = is_on("hires_textures");
    // a cheat is better than the hack
    let has_hack = is_on("widescreen_hack") && !is_on("enable_cheats");
    let shaders = match settings.text("ubershaders", "no_ubershader") {
        b"no_ubershader" => b"0",
        shaders => shaders,
    };
    let is_waiting = is_on("wait_for_shaders") && is_vulkan(settings);
    section(ini, "Settings")
        .set("AspectRatio", settings.text("dolphin_aspect_ratio", "0"))
        .set("ShowFPS", on(is_on("showFPS")))
        .set("HiresTextures", on(has_textures))
        .set("CacheHiresTextures", on(has_textures))
        .set("wideScreenHack", on(has_hack))
        .set("ShaderCompilationMode", shaders)
        .set("WaitForShadersBeforeStarting", on(is_waiting))
        .set(
            "InternalResolution",
            settings.text("internal_resolution", "1"),
        )
        .set("MSAA", settings.text("antialiasing", "0"))
        .set("SSAA", on(is_on("use_ssaa")));
    let has_sync = settings.is_on("vsync", true);
    section(ini, "Hardware").set("VSync", on(has_sync));

    let mut enhancements = section(ini, "Enhancements");
    let anisotropy = settings.text("anisotropic_filtering", "-1");
    enhancements.set("MaxAnisotropy", anisotropy);
    // without a choice, that of the player in Dolphin stays
    if let Some(chosen) = settings.get("dolphin_shaderset") {
        match dolphin_shaders::name(chosen) {
            b"" => enhancements.remove("PostProcessingShader"),
            name => enhancements.set("PostProcessingShader", name),
        };
    }
    let is_fast = is_on("perf_hacks");
    for (key, value) in FASTER_ENHANCEMENTS {
        if is_fast {
            enhancements.set(key, value);
        } else {
            enhancements.remove(key);
        }
    }
    let is_sampled = is_on("manual_texture_sampling");
    let mut hacks = section(ini, "Hacks");
    hacks
        .set("VISkip", on(is_on("vbi_hack")))
        .set("FastTextureSampling", on(!is_sampled));
    for (key, value) in FASTER_HACKS {
        if is_fast {
            hacks.set(key, value);
        } else {
            hacks.remove(key);
        }
    }
}

fn achievements(settings: &Settings) -> Ini {
    let mut ini = Ini::parse(b"");
    let mut keys = section(&mut ini, "Achievements");
    if settings.is_on("retroachievements", false) {
        keys.set_all(settings, ACHIEVEMENTS);
    } else {
        keys.set("Enabled", "False");
    }
    ini
}

fn write_files(launch: &Launch, user: &Path, is_wii: bool) -> io::Result<()> {
    let config = user.join("Config");
    let change = |name: &str, change: &dyn Fn(&mut Ini)| {
        let mut ini = load(&config.join(name));
        change(&mut ini);
        write(&config.join(name), &ini.to_text())
    };
    change("Dolphin.ini", &|ini| configure(launch, user, is_wii, ini))?;
    change("GFX.ini", &|ini| configure_video(launch, ini))?;
    let pads = |ini: &mut Ini| dolphin_pads::configure(launch, user, ini);
    change("GCPadNew.ini", &pads)?;
    if is_wii {
        let remotes = |ini: &mut Ini| dolphin_wiimotes::configure(launch, user, ini);
        change("WiimoteNew.ini", &remotes)?;
    }
    let hotkeys = dolphin_pads::hotkeys(launch);
    write(&config.join("Hotkeys.ini"), &hotkeys.to_text())?;
    let achievements = achievements(&launch.settings);
    let file = config.join("RetroAchievements.ini");
    write(&file, &achievements.to_text())?;
    let shader = launch.settings.text("dolphin_shaderset", "");
    dolphin_shaders::write_file(user, dolphin_shaders::name(shader))?;

    let saves = launch.paths.saves;
    link_folder(&user.join("GC"), &saves.join("gamecube/GC"));
    link_folder(&user.join("Wii"), &saves.join("wii/Wii"));
    link_folder(&user.join("StateSaves"), &saves.join("dolphin/StateSaves"));
    link_folder(&user.join("ScreenShots"), launch.paths.screenshots);
    Ok(())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let (settings, paths) = (&launch.settings, &launch.paths);
    let is_wii = launch.system_name == b"wii";
    if !is_wii && launch.system_name != b"gamecube" {
        let message = [
            b"Dolphin runs GameCube and Wii games, not \"",
            launch.system_name,
            b"\".",
        ];
        return Err(Error::new(Reason::InvalidConfiguration, message.concat()));
    }
    let user = &paths.configs.join("dolphin");
    let shared = [user, paths.saves, paths.screenshots, parent(launch.rom)];
    let mut command = program::command(launch, "dolphin", &["dolphin-emu"], &shared)
        .ok_or_else(|| Error::missing("Dolphin", CATALOG_OR_PACKAGE))?;
    write_files(launch, user, is_wii).map_err(|error| Error::cannot_write("Dolphin", &error))?;

    command.add([b"-b", b"-u", bytes(user)]); // it stops with the game
    if is_wii {
        // the settings of the console, that Dolphin writes in its storage
        let is_first = |key| {
            if settings.text(key, "") == b"1" {
                "1"
            } else {
                "0"
            }
        };
        let language = settings.text("wii_language", wii_language(&launch.locale()));
        command.add([
            "-C",
            &format!("SYSCONF.IPL.AR={}", is_first("tv_mode")),
            "-C",
        ]);
        command.add_joined(&[b"SYSCONF.IPL.LNG=", language]);
        let bar = is_first("sensorbar_position");
        command.add(["-C", &format!("SYSCONF.BT.BAR={bar}")]);
    }
    if !launch.state.file.as_os_str().is_empty() {
        command.add_joined(&[b"--save_state=", bytes(launch.state.file)]);
    }
    command.add([b"-e", bytes(launch.rom)]);
    command.overlay = launch
        .bezel()
        .map_or(Vec::new(), |file| bytes(&file).into());
    Ok(command)
}
