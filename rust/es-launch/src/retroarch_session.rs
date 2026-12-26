// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

//! The saved states of `RetroArch`, its achievements, its translations, and the games with other players.

use crate::launch::{Command, Launch, Mode, Netplay};
use crate::retroarch_config::Config;

pub fn configure(launch: &Launch, config: &mut Config) {
    set_states(launch, config);
    set_achievements(launch, config);
    set_translation(launch, config);
    if let Some(netplay) = &launch.netplay {
        set_netplay(launch, netplay, config);
    }
}

fn set_states(launch: &Launch, config: &mut Config) {
    let state = &launch.state;
    let is_saved = launch.settings.is_on("autosave", false);
    config.set_on("savestate_auto_save", is_saved);
    config.set_on("savestate_auto_load", is_saved || state.is_automatic);
    // each state in its own slot, or fifty of them
    let is_incremental = launch.settings.is_on("incrementalsavestates", true);
    config.set_on("savestate_auto_index", is_incremental);
    config.set(
        "savestate_max_keep",
        if is_incremental { "0" } else { "50" },
    );
    config.set_number("state_slot", state.slot.or(state.last_slot).unwrap_or(0));
}

fn set_achievements(launch: &Launch, config: &mut Config) {
    let settings = &launch.settings;
    // not with other players
    let is_on = settings.is_on("retroachievements", false) && launch.netplay.is_none();
    config.set_on("cheevos_enable", is_on);
    if !is_on {
        return;
    }
    config.set(
        "cheevos_username",
        settings.text("retroachievements.username", ""),
    );
    if let Some(token) = settings.get("retroachievements.token") {
        config.set("cheevos_token", token);
        config.set("cheevos_password", "");
    } else {
        let password = settings.text("retroachievements.password", "");
        config.set("cheevos_password", password);
    }
    for (key, option) in [
        ("cheevos_hardcore_mode_enable", "retroachievements.hardcore"),
        (
            "cheevos_leaderboards_enable",
            "retroachievements.leaderboards",
        ),
        ("cheevos_verbose_enable", "retroachievements.verbose"),
        ("cheevos_auto_screenshot", "retroachievements.screenshot"),
        (
            "cheevos_challenge_indicators",
            "retroachievements.challenge_indicators",
        ),
        ("cheevos_start_active", "retroachievements.encore"),
        (
            "cheevos_richpresence_enable",
            "retroachievements.richpresence",
        ),
        ("cheevos_test_unofficial", "retroachievements.unofficial"),
    ] {
        config.set_on(key, settings.is_on(option, false));
    }
}

fn set_translation(launch: &Launch, config: &mut Config) {
    let settings = &launch.settings;
    let is_on = settings.is_on("ai_service_enabled", false);
    config.set_on("ai_service_enable", is_on);
    if !is_on {
        return;
    }
    config.set("ai_service_mode", "0");
    config.set("ai_service_source_lang", "0");
    config.set_on(
        "ai_service_pause",
        settings.is_on("ai_service_pause", false),
    );
    // the address has the language. Without one in ES, that of RetroArch stays.
    if let Some(address) = settings.get("ai_service_url") {
        let mark = if address.contains(&b'?') { b"&" } else { b"?" };
        let language = settings.text("ai_target_lang", "En");
        let address = [address, mark, b"target_lang=", language].concat();
        config.set("ai_service_url", address);
    }
}

/// The one who starts the game chooses the port, and gives it to the others
/// When nobody asks for another one
const USUAL_PORT: i32 = 55435;

fn port(launch: &Launch, netplay: &Netplay) -> i32 {
    match netplay.mode {
        Mode::Host if netplay.port == USUAL_PORT => {
            launch.settings.number("netplay.port", netplay.port)
        }
        // the one of a match is where ES goes
        Mode::Host | Mode::Client | Mode::Spectator => netplay.port,
    }
}

fn nickname<'a>(launch: &Launch<'a>, netplay: &Netplay<'a>) -> &'a [u8] {
    if netplay.nickname.is_empty() {
        launch.settings.text("netplay.nickname", "Player")
    } else {
        netplay.nickname
    }
}

fn set_netplay(launch: &Launch, netplay: &Netplay, config: &mut Config) {
    let settings = &launch.settings;
    config.set_on("cheevos_hardcore_mode_enable", false);
    config.set_number("netplay_ip_port", port(launch, netplay));
    config.set("netplay_nickname", nickname(launch, netplay));
    if let Some(frames) = settings.get("netplay.frames") {
        config.set("netplay_input_latency_frames_min", frames);
    }
    let is_spectator = netplay.mode == Mode::Spectator;
    config.set_on("netplay_start_as_spectator", is_spectator);
    match netplay.mode {
        Mode::Host => {
            let password = settings.text("netplay.password", "");
            config.set("netplay_password", password);
            let password = settings.text("netplay.spectatepassword", "");
            config.set("netplay_spectate_password", password);
        }
        Mode::Client => {
            config.set("netplay_ip_address", netplay.host);
            config.set("netplay_password", netplay.password);
        }
        Mode::Spectator => {
            config.set("netplay_ip_address", netplay.host);
            config.set("netplay_spectate_password", netplay.password);
        }
    }
    let is_public = settings.is_on("netplay_public_announce", true);
    config.set_on("netplay_public_announce", is_public);

    // a server between the players, for those who cannot open a port
    let relay = settings.text("netplay.relay", "none");
    config.set_on("netplay_use_mitm_server", relay != b"none");
    if relay != b"none" {
        config.set("netplay_mitm_server", relay);
    }
    if relay == b"custom" {
        let server = settings.text("netplay.customserver", "");
        config.set("netplay_custom_mitm_server", server);
    }
}

pub fn add_arguments(launch: &Launch, command: &mut Command) {
    if let Some(netplay) = &launch.netplay {
        if netplay.mode == Mode::Host {
            command.add(["--host"]);
        } else {
            command.add([b"--connect", netplay.host]);
        }
        command.add(["--port", &port(launch, netplay).to_string()]);
        if !netplay.session.is_empty() {
            command.add([b"--mitm-session", netplay.session]);
        }
        command.add([b"--nick", nickname(launch, netplay)]);
    }
    // RetroArch loads the automatic one by itself
    let state = &launch.state;
    let is_chosen = !state.file.as_os_str().is_empty() && !state.is_automatic;
    if let Some(slot) = state.slot.filter(|_| is_chosen) {
        command.add(["-e", &slot.to_string()]);
    }
}
