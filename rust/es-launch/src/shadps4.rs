// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.shadps4), Copyright (c) 2026 The Batocera Team.

//! shadPS4, for the `PlayStation` 4. A game is its dumped folder, started by its `eboot.bin`, or a `.zar` archive.
//! The settings are in `shadPS4/config.json`, in a folder that ES gives as `XDG_DATA_HOME`.

use crate::files::{parent, split_name, write};
use crate::launch::{bytes, Command, Error, Launch, Reason, CATALOG};
use crate::program;
use es_utils::json::{Json, Value};
use std::path::{Path, PathBuf};
use std::{fs, io};

/// What the emulator starts
fn game_file(rom: &Path) -> PathBuf {
    if split_name(rom).1.eq_ignore_ascii_case(b".zar") {
        rom.into()
    } else if rom.is_dir() {
        rom.join("eboot.bin")
    } else {
        parent(rom).join("eboot.bin")
    }
}

/// The folder of all the games
fn games_folder<'a>(game: &'a Path, rom: &Path) -> &'a Path {
    if game == rom {
        parent(game)
    } else {
        parent(parent(game))
    }
}

struct Group<'a>(&'a mut Json, usize);

impl Group<'_> {
    fn set(&mut self, name: &str, value: Value) {
        let node = self.0.get_or_add(self.1, name.as_bytes());
        self.0.set(node, value);
    }

    fn set_path(&mut self, name: &str, path: &Path) {
        self.set(name, Value::Text(bytes(path).into()));
    }
}

fn settings(launch: &Launch, saves: &Path, games: &Path, text: &[u8]) -> Vec<u8> {
    let is_object = |json: &Json| matches!(json.value(0), Value::Object(_));
    let mut json = Json::parse(text).ok().filter(is_object).unwrap_or_default();
    let options = &launch.settings;
    let on = |key, usual| Value::Bool(options.is_on(key, usual));
    let number = |key, usual| Value::Integer(options.number(key, usual).into());

    let general = json.get_or_add(0, b"General");
    let mut group = Group(&mut json, general);
    group.set("discord_rpc_enabled", Value::Bool(false));
    group.set_path("home_dir", saves);
    group.set_path("addon_install_dir", &games.join("DLC"));
    group.set("install_dirs", Value::Array(Vec::new()));
    group.set("show_fps_counter", on("shadps4_show_fps", false));
    group.set("neo_mode", on("shadps4_neo_mode", false));
    group.set("console_language", number("shadps4_console_lang", 1));
    let folders = json.get_or_add(general, b"install_dirs");
    let folder = json.push(folders);
    let mut group = Group(&mut json, folder);
    group.set("enabled", Value::Bool(true));
    group.set_path("path", games);

    let gpu = json.get_or_add(0, b"GPU");
    let mut group = Group(&mut json, gpu);
    group.set("full_screen", Value::Bool(true));
    let mode = b"Fullscreen (Borderless)";
    group.set("full_screen_mode", Value::Text(mode.into()));
    let [width, height] = launch.screen;
    if width > 0 && height > 0 {
        group.set("window_width", Value::Integer(width.into()));
        group.set("window_height", Value::Integer(height.into()));
    }
    group.set("fsr_enabled", on("shadps4_fsr", false));
    group.set("rcas_enabled", on("shadps4_rcas", true));
    group.set("hdr_allowed", on("shadps4_hdr", false));
    let mode = options.text("shadps4_present_mode", "Mailbox");
    group.set("present_mode", Value::Text(mode.into()));
    let frequency = match options.number("shadps4_vblank_freq", 60) {
        frequency @ 1.. => frequency,
        _ => 60,
    };
    group.set("vblank_frequency", Value::Integer(frequency.into()));
    group.set("copy_gpu_buffers", on("shadps4_copy_gpu_buffers", false));
    group.set("readbacks_mode", number("shadps4_readbacks_mode", 0));
    group.set("direct_memory_access_enabled", on("shadps4_dma", false));

    let vulkan = json.get_or_add(0, b"Vulkan");
    let mut group = Group(&mut json, vulkan);
    group.set("pipeline_cache_enabled", Value::Bool(true));
    let is_archived = on("shadps4_pipeline_cache", false);
    group.set("pipeline_cache_archived", is_archived);
    let log = json.get_or_add(0, b"Log");
    Group(&mut json, log).set("enable", on("shadps4_logging", true));

    [&json.to_text(0, Some(2))[..], b"\n"].concat()
}

fn configure(launch: &Launch, home: &Path, saves: &Path, games: &Path) -> io::Result<()> {
    let home = home.join("shadPS4");
    fs::create_dir_all(saves)?;
    fs::create_dir_all(home.join("input_config"))?; // it hangs without this folder
    let file = home.join("config.json");
    let text = fs::read(&file).unwrap_or_default();
    write(&file, &settings(launch, saves, games, &text))
}

pub fn start(launch: &Launch) -> Result<Command, Error> {
    launch.needs_x86_64("shadPS4")?;
    let home = &launch.paths.configs.join("shadps4");
    let saves = &launch.paths.saves.join("ps4");
    let game = &game_file(launch.rom);
    let games = games_folder(game, launch.rom);
    if !game.exists() {
        // the bytes of the path, even when they are not UTF-8
        let message = [
            b"shadPS4 starts a game from its folder: ",
            bytes(game),
            b" was not found.",
        ];
        return Err(Error::new(Reason::Other, message.concat()));
    }

    let names = ["shadps4", "shadPS4"];
    let mut command = program::command(launch, "shadps4", &names, &[home, saves, games])
        .ok_or_else(|| Error::missing("shadPS4", CATALOG))?;
    configure(launch, home, saves, games)
        .map_err(|error| Error::cannot_write("shadPS4", &error))?;

    command.add([b"--game", bytes(game), b"--fullscreen", b"true"]);
    command.set_variable("XDG_DATA_HOME", bytes(home));
    command.is_closed_by_hotkey = true;
    Ok(command)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_file_of_the_folder_starts_the_game() {
        let file = |rom| game_file(Path::new(rom));
        let game = Path::new("/none/ps4/A/eboot.bin");
        assert_eq!(file("/none/ps4/A/A.ps4"), game);
        assert_eq!(file("/none/ps4/A.ZAR"), Path::new("/none/ps4/A.ZAR"));
        let games = Path::new("/none/ps4");
        assert_eq!(games_folder(game, Path::new("/none/ps4/A")), games);
        let archive = Path::new("/none/ps4/A.zar");
        assert_eq!(games_folder(archive, archive), games);
    }
}
