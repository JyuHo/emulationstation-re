// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

//! The configuration that `RetroArch` adds to the usual one for a challenge, or a match against a friend: no saved
//! state, rewind, cheat or menu, saves of its own, the options of the core that everybody has, and the port where ES
//! reads the score. The files of the player do not change.

use crate::cores::Core;
use crate::files::write;
use crate::launch::{bytes, path, Challenge, Launch, Netplay, Settings};
use crate::retroarch_config::Config;
use std::fs;
use std::io;
use std::path::PathBuf;

/// The shortcuts that change how the game runs, or show the menu that does. Quitting, starting again, pausing, the
/// volume and the screenshots stay.
const FORBIDDEN: [&str; 27] = [
    "load_state",
    "save_state",
    "state_slot_increase",
    "state_slot_decrease",
    "play_replay",
    "record_replay",
    "halt_replay",
    "replay_slot_increase",
    "replay_slot_decrease",
    "rewind",
    "toggle_fast_forward",
    "hold_fast_forward",
    "toggle_slowmotion",
    "hold_slowmotion",
    "frame_advance",
    "cheat_toggle",
    "cheat_index_plus",
    "cheat_index_minus",
    "runahead_toggle",
    "preempt_toggle",
    "menu_toggle",
    "desktop_menu_toggle",
    "netplay_host_toggle",
    "netplay_game_watch",
    "disk_eject_toggle",
    "disk_next",
    "disk_prev",
];

const TURNED_OFF: [&str; 13] = [
    "savestate_auto_save",
    "savestate_auto_load",
    "rewind_enable",
    "run_ahead_enabled",
    "preemptive_frames_enable",
    "apply_cheats_after_load",
    "apply_cheats_after_toggle",
    "cheevos_enable",
    "stdin_cmd_enable",
    "auto_overrides_enable",
    "auto_remaps_enable",
    "game_specific_options",
    "config_save_on_exit",
];

/// Everybody plays without the options of the player: some change the difficulty, or the number of lives
fn options(launch: &Launch, core: &Core, challenge: &Challenge) -> Config {
    let same = Launch {
        settings: Settings::default(),
        ..launch.clone()
    };
    let mut options = Config::default();
    core.set_options(&same, &mut options);
    for (key, value) in &challenge.options {
        options.set(key, value);
    }
    options
}

fn lock(config: &mut Config) {
    for key in TURNED_OFF {
        config.set_on(key, false);
    }
    for shortcut in FORBIDDEN {
        for device in ["", "_btn", "_axis", "_mbtn"] {
            config.set(format!("input_{shortcut}{device}"), "nul");
        }
    }
    config.set("input_menu_toggle_gamepad_combo", "0");
}

/// A match against a friend: only the two of them, without a pause that one could use
fn set_match(netplay: &Netplay, config: &mut Config) {
    config.set("netplay_password", netplay.password);
    config.set("netplay_spectate_password", netplay.password);
    config.set_on("netplay_public_announce", netplay.is_announced);
    let has_relay = !netplay.relay.is_empty();
    // with a relay, nobody has to reach this computer
    let is_open = netplay.is_announced && !has_relay;
    config.set_on("netplay_nat_traversal", is_open);
    config.set_on("netplay_use_mitm_server", has_relay);
    if has_relay {
        config.set("netplay_mitm_server", "custom");
        config.set("netplay_custom_mitm_server", netplay.relay);
    }
    config.set_on("netplay_start_as_spectator", false);
    config.set("netplay_max_connections", "1");
    for key in [
        "netplay_allow_pausing",
        "netplay_allow_slaves",
        "netplay_require_slaves",
    ] {
        config.set_on(key, false);
    }
}

/// Gives the file that `RetroArch` must read last
pub fn write_files(launch: &Launch, core: &Core, challenge: &Challenge) -> io::Result<PathBuf> {
    let folder = launch.paths.configs.join("retroarch/challenge");
    let saves = launch.paths.saves.join(challenge.folder);
    let saves = saves.join(path(launch.system_name));
    let options_file = folder.join("core-options.cfg");

    let mut config = Config::default();
    lock(&mut config);
    config.set("core_options_path", bytes(&options_file));
    config.set("savefile_directory", bytes(&saves));
    config.set("savestate_directory", bytes(&saves));
    if let Some(netplay) = &launch.netplay {
        set_match(netplay, &mut config);
    }
    config.set_on("network_cmd_enable", true);
    config.set_number("network_cmd_port", challenge.command_port);

    fs::create_dir_all(&saves)?;
    fs::create_dir_all(&folder)?;
    let options = options(launch, core, challenge);
    write(&options_file, &options.to_text())?;
    let file = folder.join("challenge.cfg");
    write(&file, &config.to_text())?;
    Ok(file)
}
