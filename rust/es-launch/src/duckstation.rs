// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

//! `DuckStation`, for the `PlayStation`. All its files are in `$XDG_CONFIG_HOME/duckstation`.

use crate::config::Value::{self, Chosen, Fixed, Switch};
use crate::config::{load, section};
use crate::files::{name, parent, split_name, write};
use crate::launch::{bytes, path, Command, Error, Launch, CATALOG_OR_PACKAGE};
use crate::program;
use crate::{duckstation_bios, duckstation_pads};
use es_utils::ini::Ini;
use std::path::{Path, PathBuf};
use std::{fs, io};

/// ES updates the emulators: the windows of the `AppImage` that ask to do it would be over the game
const MAIN: &[(&str, Value)] = &[
    ("SettingsVersion", Fixed("3")),
    ("InhibitScreensaver", Fixed("true")),
    ("StartPaused", Fixed("false")),
    ("StartFullscreen", Fixed("true")),
    ("PauseOnFocusLoss", Fixed("false")),
    ("PauseOnMenu", Fixed("true")),
    ("ConfirmPowerOff", Fixed("false")),
    ("ApplyGameSettings", Fixed("true")),
    ("SetupWizardIncomplete", Fixed("false")),
    ("EnableDiscordPresence", Fixed("false")),
    ("AutoEnableAnalog", Fixed("true")),
    ("NoDesktopFile", Fixed("true")),
    ("EmulationSpeed", Chosen("duckstation_clocking", "1")),
    ("SyncToHostRefreshRate", Chosen("duckstation_hrr", "false")),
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
    ("EncoreMode", Switch("retroachievements.encore", false)),
    (
        "UnofficialTestMode",
        Switch("retroachievements.unofficial", false),
    ),
];

const INPUTS: &[(&str, Value)] = &[
    ("SDL", Fixed("true")),
    ("SDLControllerEnhancedMode", Fixed("false")),
    ("Evdev", Fixed("false")),
    ("XInput", Fixed("false")),
    ("RawInput", Fixed("false")),
];

const VIDEO: &[(&str, Value)] = &[
    ("Renderer", Chosen("duckstation_gfxbackend", "OpenGL")),
    (
        "ResolutionScale",
        Chosen("duckstation_resolution_scale", "1"),
    ),
    (
        "WidescreenHack",
        Chosen("duckstation_widescreen_hack", "false"),
    ),
    ("ForceNTSCTimings", Chosen("duckstation_60hz", "false")),
    (
        "TextureFilter",
        Chosen("duckstation_texture_filtering", "Nearest"),
    ),
    ("PGXPEnable", Chosen("duckstation_pgxp", "true")),
    ("PGXPCulling", Chosen("duckstation_pgxp", "true")),
    ("PGXPTextureCorrection", Chosen("duckstation_pgxp", "true")),
    ("PGXPPreserveProjFP", Chosen("duckstation_pgxp", "true")),
    ("PGXPDepthBuffer", Chosen("duckstation_pgxp_depth", "false")),
    ("TrueColor", Chosen("duckstation_truecolour", "false")),
    ("ScaledDithering", Chosen("duckstation_dithering", "true")),
    (
        "DisableInterlacing",
        Chosen("duckstation_interlacing", "false"),
    ),
];

const DISPLAY: &[(&str, Value)] = &[
    ("VSync", Chosen("duckstation_vsync", "false")),
    ("CropMode", Chosen("duckstation_CropMode", "Overscan")),
    ("ShowOSDMessages", Chosen("duckstation_osd", "false")),
    ("OptimalFramePacing", Chosen("duckstation_ofp", "false")),
];

fn language(locale: &[u8]) -> &'static str {
    match locale {
        b"de_DE" => "de",
        b"fr_FR" => "fr",
        b"es_ES" => "es",
        b"he_IL" => "he",
        b"it_IT" => "it",
        b"ja_JP" => "ja",
        b"nl_NL" => "nl",
        b"pl_PL" => "pl",
        b"pt_BR" => "pt-br",
        b"pt_PT" => "pt-pt",
        b"ru_RU" => "ru",
        b"zh_CN" => "zh-cn",
        _ => "en",
    }
}

/// The number that a text starts with, as `stoi` of C++. Nothing when it is too big.
fn leading_number(text: &[u8]) -> Option<i32> {
    let text = text.trim_ascii_start();
    let sign = usize::from(matches!(text.first(), Some(b'-' | b'+')));
    let digits = text[sign..].iter().take_while(|c| c.is_ascii_digit());
    let number = &text[..sign + digits.count()];
    std::str::from_utf8(number).ok()?.parse().ok()
}

fn configure(launch: &Launch, ini: &mut Ini) -> Result<(), Error> {
    let (settings, paths) = (&launch.settings, &launch.paths);
    let mut main = section(ini, "Main");
    main.set_all(settings, MAIN)
        .set("Language", language(&launch.locale()))
        .set_on("RewindEnable", true)
        .set("RewindFrequency", "1");
    // the seconds that the player can go back
    match settings.text("duckstation_rewind", "") {
        time @ (b"120" | b"90" | b"60" | b"30" | b"15") => main.set("RewindSaveSlots", time),
        b"10" => main
            .set("RewindSaveSlots", "100")
            .set("RewindFrequency", "0.100000"),
        b"5" => main
            .set("RewindSaveSlots", "50")
            .set("RewindFrequency", "0.050000"),
        _ => main.set_on("RewindEnable", false),
    };
    section(ini, "AutoUpdater").set("CheckAtStartup", "false");
    section(ini, "Console")
        .set("Region", settings.text("duckstation_region", "Auto"))
        .set("EnableCheats", settings.text("duckstation_cheats", "false"));
    duckstation_bios::configure(launch, ini)?;

    let mode = settings.text("duckstation_executionmode", "Recompiler");
    section(ini, "CPU").set("ExecutionMode", mode);
    if let Some(speed) = settings.get("duckstation_overclock") {
        let speed = leading_number(speed).map_or(100, |speed| speed.clamp(1, 1000));
        section(ini, "CPU")
            .set_on("OverclockEnable", speed != 100)
            .set_number("OverclockNumerator", speed)
            .set("OverclockDenominator", "100");
    }
    configure_video(launch, ini);
    section(ini, "GameList").set("RecursivePaths", bytes(parent(launch.rom)));
    if settings.is_on("retroachievements", false) {
        section(ini, "Cheevos").set_all(settings, ACHIEVEMENTS);
    } else {
        section(ini, "Cheevos").set("Enabled", "false");
    }

    // in the folder "textures/<number of the game>"
    let textures = settings.text("duckstation_custom_textures", "");
    let has_textures = !matches!(textures, b"false" | b"0");
    section(ini, "TextureReplacements")
        .set_on("EnableVRAMWriteReplacements", has_textures)
        .set_on("PreloadTextures", textures == b"preload");
    section(ini, "InputSources").set_all(settings, INPUTS);
    let saves = paths.saves.join("psx");
    section(ini, "MemoryCards").set("Directory", bytes(&saves));
    section(ini, "Folders")
        .set("SaveStates", bytes(&saves.join("duckstation")))
        .set("Screenshots", bytes(paths.screenshots))
        .set("Cache", bytes(&paths.cache.join("duckstation")));
    let without_sbi = settings.text("duckstation_boot_without_sbi", "false");
    section(ini, "CDROM").set("AllowBootingWithoutSBIFile", without_sbi);
    section(ini, "UI").set("UnofficialBuildWarningConfirmed", "true");
    duckstation_pads::configure(launch, ini);
    Ok(())
}

/// The game fills the screen, whatever its shape: it would be under a bezel
fn is_stretched(launch: &Launch) -> bool {
    let settings = &launch.settings;
    settings.is_on("duckstation_stretch", false)
        || settings.text("duckstation_ratio", "") == b"Auto (Match Window)"
}

fn configure_video(launch: &Launch, ini: &mut Ini) {
    let settings = &launch.settings;
    // "4" or "4-ssaa"
    let antialiasing = settings.text("duckstation_antialiasing", "1");
    let is_per_sample = antialiasing.windows(4).any(|part| part == b"ssaa");
    let mut parts = antialiasing.split(|c| *c == b'-');
    let threaded = settings.text("duckstation_threadedpresentation", "false");
    section(ini, "GPU")
        .set_all(settings, VIDEO)
        .set_on("PerSampleShading", is_per_sample)
        .set("Multisamples", parts.next().unwrap_or_default())
        .set("ThreadedPresentation", threaded);

    let ratio = if is_stretched(launch) {
        b"Stretch To Fill"
    } else {
        settings.text("duckstation_ratio", "Auto (Game Native)")
    };
    let mut display = section(ini, "Display");
    display.set("AspectRatio", ratio).set_all(settings, DISPLAY);
    // two options of ES for one key: without them, DuckStation chooses
    let whole = settings.get("duckstation_integer");
    let smooth = settings.get("duckstation_linear");
    match (whole, smooth) {
        (None, None) => display.remove("Scaling"),
        (Some(b"true"), Some(b"false")) => display.set("Scaling", "NearestInteger"),
        (Some(b"true"), _) => display.set("Scaling", "BilinearInteger"),
        (_, Some(b"false")) => display.set("Scaling", "Nearest"),
        _ => display.set("Scaling", "BilinearSmooth"),
    };
    let stretch = settings.text("duckstation_audio_mode", "TimeStretch");
    section(ini, "Audio").set("StretchMode", stretch);
}

/// `DuckStation` searches the discs of a list from its own folder: this writes another list, with their whole paths
fn whole_list(list: &Path, folder: &Path) -> io::Result<PathBuf> {
    let text = fs::read(list).unwrap_or_default();
    let mut out = Vec::new();
    for mut line in text.split(|c| *c == b'\n') {
        while let [rest @ .., b'\r' | b' '] = line {
            line = rest;
        }
        if matches!(line, [] | [b'#', ..]) {
            continue;
        }
        let disc = path(line);
        if disc.is_absolute() && disc.exists() {
            out.extend(line);
        } else {
            let start = line.iter().position(|c| *c != b'/');
            let disc = path(&line[start.unwrap_or(line.len())..]);
            out.extend(bytes(&parent(list).join(disc)));
        }
        out.push(b'\n');
    }
    if out.is_empty() {
        return Ok(list.into());
    }
    let whole = folder.join(path(name(list)));
    write(&whole, &out)?;
    Ok(whole)
}

/// Gives the game to start
fn write_files(launch: &Launch, home: &Path, file: &Path, ini: &Ini) -> io::Result<PathBuf> {
    let paths = &launch.paths;
    fs::create_dir_all(paths.saves.join("psx/duckstation"))?;
    fs::create_dir_all(paths.screenshots)?;
    fs::create_dir_all(paths.cache.join("duckstation"))?;
    write(file, &ini.to_text())?;
    if split_name(launch.rom).1 == b".m3u" {
        whole_list(launch.rom, &home.join("m3u"))
    } else {
        Ok(launch.rom.into())
    }
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    let paths = &launch.paths;
    let home = &paths.configs.join("duckstation");
    let saves = &paths.saves.join("psx");
    let shared = [
        home,
        saves,
        paths.bios,
        paths.screenshots,
        paths.cache,
        parent(launch.rom),
    ];
    let names = ["duckstation-qt", "duckstation"];
    let mut command = program::command(launch, "duckstation", &names, &shared)
        .ok_or_else(|| Error::missing("DuckStation", CATALOG_OR_PACKAGE))?;
    // this file is enough for DuckStation to keep everything there
    let file = program::settings_folder(&command, home.join("duckstation"), "");
    let file = file.join("settings.ini");
    let mut ini = load(&file);
    configure(launch, &mut ini)?;
    let game = write_files(launch, home, &file, &ini)
        .map_err(|error| Error::cannot_write("DuckStation", &error))?;

    command.add(["-batch", "-nogui", "-fullscreen"]);
    if !launch.state.file.as_os_str().is_empty() {
        command.add([b"-statefile", bytes(launch.state.file)]);
    }
    command.add([b"--", bytes(&game)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    if !is_stretched(launch) {
        command.overlay = launch
            .bezel()
            .map_or(Vec::new(), |file| bytes(&file).into());
    }
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_number_can_have_a_text_after_it() {
        for (text, expected) in [
            ("250%", Some(250)),
            (" -3", Some(-3)),
            ("+5", Some(5)),
            ("x", None),
            ("-", None),
            ("99999999999", None),
        ] {
            assert_eq!(leading_number(text.as_bytes()), expected, "{text}");
        }
    }
}
