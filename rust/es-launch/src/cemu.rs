// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.cemu), Copyright (c) 2026 The Batocera Team.

//! Cemu, for the Wii U. Its settings are in `$XDG_CONFIG_HOME/Cemu`, and the storage of the console in `mlc01`, with
//! the saves of ES. The keys of the games stay with the BIOS.

use crate::cemu_pads;
use crate::files::{link_file, list, name, parent, split_name, write};
use crate::launch::{bytes, Command, Error, Launch, CATALOG_OR_PACKAGE};
use crate::program;
use es_utils::replace::{replace, Kind};
use es_utils::xml::to_utf8;
use es_utils::xml_tree::Tree;
use std::path::{Path, PathBuf};
use std::{fs, io};

/// The first node of a document, and what `Tree` gives for a child that is not there
const ROOT: u32 = 0;

/// The child with this name. It is added when there is none.
fn child(tree: &mut Tree, parent: u32, name: &str) -> u32 {
    match tree.child(parent, name.as_bytes()) {
        ROOT => tree.append(parent, name.as_bytes()),
        node => node,
    }
}

fn set(tree: &mut Tree, parent: u32, name: &str, value: impl AsRef<[u8]>) {
    let node = child(tree, parent, name);
    tree.set_text(node, value.as_ref());
}

fn set_on(tree: &mut Tree, parent: u32, name: &str, is_on: bool) {
    set(tree, parent, name, if is_on { "true" } else { "false" });
}

fn language(launch: &Launch) -> &'static str {
    let locale = match launch.settings.text("cemu_console_language", "ui") {
        b"ui" => launch.locale(),
        locale => locale.to_vec(),
    };
    match &locale[..] {
        b"ja_JP" => "0",
        b"fr_FR" => "2",
        b"de_DE" => "3",
        b"it_IT" => "4",
        b"es_ES" => "5",
        b"zh_CN" => "6",
        b"ko_KR" => "7",
        b"nl_NL" => "8",
        b"pt_PT" => "9",
        b"ru_RU" => "10",
        b"zh_TW" => "11",
        _ => "1",
    }
}

/// Cemu keeps the values that it does not know: so do we
fn configure(launch: &Launch, saves: &Path, tree: &mut Tree) {
    let settings = &launch.settings;
    let content = child(tree, ROOT, "content");
    set(tree, content, "mlc_path", bytes(&saves.join("mlc01")));
    set(tree, content, "check_update", "false");
    set(tree, content, "gp_download", "true"); // no window to welcome the player
    set(tree, content, "logflag", "0");
    set(tree, content, "advanced_ppc_logging", "false");
    set(tree, content, "use_discord_presence", "false");
    set(tree, content, "fullscreen_menubar", "false");
    set(tree, content, "vk_warning", "false");
    set(tree, content, "fullscreen", "true");
    set(tree, content, "console_language", language(launch));
    let has_pad = settings.is_on("cemu_gamepad", false);
    set_on(tree, content, "open_pad", has_pad);

    let folders = child(tree, content, "GamePaths");
    let roms = bytes(parent(launch.rom));
    let mut node = tree.first_child(folders);
    while node != ROOT && (tree.name(node) != b"Entry" || tree.text(node) != roms) {
        node = tree.next(node);
    }
    if node == ROOT {
        let entry = tree.append(folders, b"Entry");
        tree.set_text(entry, roms);
    }

    let graphic = child(tree, content, "Graphic");
    let api = settings.text("cemu_gfxbackend", "1"); // Vulkan
    set(tree, graphic, "api", api);
    let is_async = settings.is_on("cemu_async", true);
    set_on(tree, graphic, "AsyncCompile", is_async);
    if settings.get("cemu_vk_barriers").is_some() {
        let is_accurate = settings.is_on("cemu_vk_barriers", true);
        set_on(tree, graphic, "vkAccurateBarriers", is_accurate);
    }
    let has_sync = settings.is_on("cemu_gx2drawdone", false);
    set_on(tree, graphic, "GX2DrawdoneSync", has_sync);
    for (key, option, usual) in [
        ("VSync", "cemu_vsync", "1"),
        ("UpscaleFilter", "cemu_upscale", "2"),
        ("DownscaleFilter", "cemu_downscale", "0"),
        ("FullscreenScaling", "cemu_aspect", "0"),
    ] {
        set(tree, graphic, key, settings.text(option, usual));
    }

    let overlay = child(tree, graphic, "Overlay");
    set(tree, overlay, "Position", "3");
    let has_overlay = settings.is_on("cemu_overlay", false);
    for key in [
        "FPS",
        "DrawCalls",
        "CPUUsage",
        "CPUPerCoreUsage",
        "RAMUsage",
        "VRAMUsage",
    ] {
        set_on(tree, overlay, key, has_overlay);
    }
    let messages = child(tree, graphic, "Notification");
    set(tree, messages, "Position", "1");
    let has_messages = settings.is_on("cemu_notifications", false);
    for key in [
        "ControllerProfiles",
        "ControllerBattery",
        "ShaderCompiling",
        "FriendService",
    ] {
        set_on(tree, messages, key, has_messages);
    }

    let audio = child(tree, content, "Audio");
    set(tree, audio, "api", "3"); // cubeb
    let channels = settings.text("cemu_audio_channels", "1");
    set(tree, audio, "TVChannels", channels);
    set(tree, audio, "TVVolume", "100");
}

/// The program of a game that is a folder: a `.rpx` file in its folder "code"
fn find_program(folder: &Path) -> Option<PathBuf> {
    list(folder).find_map(|file| {
        if split_name(&file).1 == b".rpx" && name(folder) == b"code" {
            return Some(file);
        }
        let is_folder = file.symlink_metadata().is_ok_and(|data| data.is_dir());
        is_folder.then(|| find_program(&file))?
    })
}

fn write_files(launch: &Launch, config: &Path, data: &Path) -> io::Result<()> {
    let saves = &launch.paths.saves.join("wiiu");
    let file = config.join("settings.xml");
    let text = fs::read(&file).unwrap_or_default();
    // of a damaged file, only what is before the error is kept
    let (mut tree, _) = Tree::parse(to_utf8(&text).into_owned(), false);
    configure(launch, saves, &mut tree);

    let profiles = config.join("controllerProfiles");
    fs::create_dir_all(saves.join("mlc01"))?;
    fs::create_dir_all(&profiles)?;
    write(&file, &tree.to_xml(b"  "))?;
    for player in 0..8 {
        let file = profiles.join(format!("controller{player}.xml"));
        let _ = fs::remove_file(&file);
        if let Some(pad) = launch.pads.get(player) {
            let profile = cemu_pads::profile(launch, pad, player == 0);
            replace(&file, &profile.to_xml(b"  "), Kind::Temporary)?;
        }
    }

    fs::create_dir_all(data)?;
    let bios = launch.paths.bios;
    let keys = [bios.join("cemu/keys.txt"), bios.join("keys.txt")];
    if let Some(keys) = keys.iter().find(|file| file.is_file()) {
        link_file(&data.join("keys.txt"), keys); // only some games need them
    }
    Ok(())
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("Cemu")?;
    let paths = &launch.paths;
    let home = &paths.configs.join("cemu");
    let saves = &paths.saves.join("wiiu");
    let shared = [home, saves, paths.bios, paths.cache, parent(launch.rom)];
    let mut command = program::command(launch, "cemu", &["cemu", "Cemu"], &shared)
        .ok_or_else(|| Error::missing("Cemu", CATALOG_OR_PACKAGE))?;
    let config = program::settings_folder(&command, home.join("Cemu"), "portable");
    let data = program::settings_folder(&command, saves.join("Cemu"), "portable");
    write_files(launch, &config, &data).map_err(|error| Error::cannot_write("Cemu", &error))?;

    let found = find_program(launch.rom);
    let game = found.as_deref().unwrap_or(launch.rom);
    command.add([b"-f", b"-g", bytes(game)]);
    command.set_variable("XDG_CONFIG_HOME", bytes(home));
    command.set_variable("XDG_DATA_HOME", bytes(saves));
    command.set_variable("XDG_CACHE_HOME", bytes(paths.cache));
    command.is_closed_by_hotkey = true;
    Ok(command)
}
