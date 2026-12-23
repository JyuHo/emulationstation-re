// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "retroarch/RetroArchChallenge.h"

#include "es-launcher/LaunchError.h"
#include "retroarch/ConfigFile.h"
#include "retroarch/Cores.h"

#include <string>

namespace es::launcher::retroarch
{
	namespace fs = std::filesystem;

	namespace
	{
		// Every shortcut that changes how the game runs, or shows the menu that does. Quitting, starting again,
		// pausing, the volume and the screenshots stay.
		constexpr const char* forbiddenHotkeys[] = {
			"load_state", "save_state", "state_slot_increase", "state_slot_decrease",
			"play_replay", "record_replay", "halt_replay", "replay_slot_increase", "replay_slot_decrease",
			"rewind", "toggle_fast_forward", "hold_fast_forward", "toggle_slowmotion", "hold_slowmotion", "frame_advance",
			"cheat_toggle", "cheat_index_plus", "cheat_index_minus",
			"runahead_toggle", "preempt_toggle",
			"menu_toggle", "desktop_menu_toggle",
			"netplay_host_toggle", "netplay_game_watch", "disk_eject_toggle", "disk_next", "disk_prev"
		};

		constexpr const char* turnedOff[] = {
			"savestate_auto_save", "savestate_auto_load", "rewind_enable",
			"run_ahead_enabled", "preemptive_frames_enable", "apply_cheats_after_load", "apply_cheats_after_toggle",
			"cheevos_enable", "stdin_cmd_enable",
			// the files that RetroArch reads by itself, after this one
			"auto_overrides_enable", "auto_remaps_enable", "game_specific_options",
			// what is only right for a challenge must not become the settings of the player
			"config_save_on_exit"
		};

		// A match against a friend: only the two of them, without a pause that one could use
		void setMatch(const Netplay& netplay, ConfigFile& config)
		{
			config.set("netplay_password", netplay.password);
			config.set("netplay_spectate_password", netplay.password);
			config.set("netplay_public_announce", netplay.announce);
			// with a relay, nobody has to reach this computer
			config.set("netplay_nat_traversal", netplay.announce && netplay.relay.empty());
			config.set("netplay_use_mitm_server", !netplay.relay.empty());
			if (!netplay.relay.empty())
			{
				config.set("netplay_mitm_server", "custom");
				config.set("netplay_custom_mitm_server", netplay.relay);
			}
			config.set("netplay_start_as_spectator", false);
			config.set("netplay_max_connections", 1);
			for (const char* key : { "netplay_allow_pausing", "netplay_allow_slaves", "netplay_require_slaves" })
				config.set(key, false);
		}
	}   // namespace

	fs::path writeChallengeConfig(const LaunchContext& ctx, const Challenge& challenge)
	{
		const fs::path folder = ctx.paths.configFor("retroarch") / "challenge";
		const fs::path saves = ctx.paths.saves / challenge.folder / ctx.game.system;
		const fs::path optionsPath = folder / "core-options.cfg";
		const fs::path configPath = folder / "challenge.cfg";

		// Not the options of the player, nor their settings: some change the difficulty, or the number of lives
		LaunchContext same = ctx;
		same.settings = Settings();
		ConfigFile options;
		coreProfile(ctx.core).setCoreOptions(same, options);
		for (const auto& [key, value] : challenge.coreOptions)
			options.set(key, value);

		ConfigFile config;
		for (const char* key : turnedOff)
			config.set(key, false);
		for (const char* hotkey : forbiddenHotkeys)
		{
			const std::string name = std::string("input_") + hotkey;
			for (const char* device : { "", "_btn", "_axis", "_mbtn" })
				config.set(name + device, "nul");
		}
		config.set("input_menu_toggle_gamepad_combo", 0);

		config.set("core_options_path", optionsPath.string());
		config.set("savefile_directory", saves.string());
		config.set("savestate_directory", saves.string());

		if (ctx.netplay)
			setMatch(*ctx.netplay, config);

		config.set("network_cmd_enable", true);
		config.set("network_cmd_port", challenge.commandPort);

		try
		{
			fs::create_directories(saves);
			fs::create_directories(folder);
			options.save(optionsPath);
			config.save(configPath);
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the configuration of the challenge: ") + e.what());
		}

		return configPath;
	}
}   // namespace es::launcher::retroarch
