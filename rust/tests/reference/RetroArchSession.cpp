// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/retroarch_session.rs replaced.
#include "reference/RetroArchGenerator.h"

#include "reference/RetroArchConfig.h"
#include "reference/RetroArchNetplay.h"

#include <string>

namespace es::launcher::reference::retroarch
{
	namespace
	{
		int netplayPort(const LaunchContext& ctx, const Netplay& netplay)
		{
			// the host listens on the port of its options, unless the match gives another one; a client joins the port it was given
			return netplay.mode == Netplay::Mode::Host && netplay.port == 55435 ? ctx.settings.getInt("netplay.port", netplay.port) : netplay.port;
		}

		std::string nickname(const LaunchContext& ctx, const Netplay& netplay)
		{
			return netplay.nickname.empty() ? ctx.settings.getString("netplay.nickname", "Player") : netplay.nickname;
		}
	}   // namespace

	void RetroArchGenerator::setSaveStates(const LaunchContext& ctx, ConfigFile& config)
	{
		const Settings& s = ctx.settings;

		bool autoSave = s.getBool("autosave", false);
		config.set("savestate_auto_save", autoSave);
		config.set("savestate_auto_load", autoSave || ctx.saveState.autoSave);

		bool incremental = s.getBool("incrementalsavestates", true);
		config.set("savestate_auto_index", incremental);
		config.set("savestate_max_keep", incremental ? 0 : 50);

		config.set("state_slot", ctx.saveState.slot.value_or(ctx.currentSlot.value_or(0)));
	}

	void RetroArchGenerator::setAchievements(const LaunchContext& ctx, ConfigFile& config)
	{
		const Settings& s = ctx.settings;

		bool enabled = s.getBool("retroachievements", false) && !ctx.netplay;
		config.set("cheevos_enable", enabled);

		if (!enabled)
			return;

		config.set("cheevos_username", s.getString("retroachievements.username"));
		if (auto token = s.get("retroachievements.token"))
		{
			config.set("cheevos_token", *token);
			config.set("cheevos_password", "");
		}
		else
			config.set("cheevos_password", s.getString("retroachievements.password"));

		detail::setBoolFromSetting(ctx, config, "cheevos_hardcore_mode_enable", "retroachievements.hardcore", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_leaderboards_enable", "retroachievements.leaderboards", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_verbose_enable", "retroachievements.verbose", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_auto_screenshot", "retroachievements.screenshot", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_challenge_indicators", "retroachievements.challenge_indicators", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_start_active", "retroachievements.encore", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_richpresence_enable", "retroachievements.richpresence", false);
		detail::setBoolFromSetting(ctx, config, "cheevos_test_unofficial", "retroachievements.unofficial", false);
	}

	void RetroArchGenerator::setTranslation(const LaunchContext& ctx, ConfigFile& config)
	{
		const Settings& s = ctx.settings;

		bool enabled = s.getBool("ai_service_enabled", false);
		config.set("ai_service_enable", enabled);
		if (!enabled)
			return;

		config.set("ai_service_mode", 0);
		config.set("ai_service_source_lang", 0);
		config.set("ai_service_pause", s.getBool("ai_service_pause", false));

		// The service gets the target language in its URL, as with batocera-launch. Without an URL
		// of ES's, the one set in RetroArch's menu stays.
		if (auto url = s.get("ai_service_url"))
		{
			std::string target = s.getString("ai_target_lang", "En");
			config.set("ai_service_url", *url + (url->find('?') == std::string::npos ? "?" : "&") + "target_lang=" + target);
		}
	}

	void RetroArchGenerator::setNetplay(const LaunchContext& ctx, ConfigFile& config)
	{
		if (!ctx.netplay)
			return;

		const Netplay& netplay = *ctx.netplay;
		const Settings& s = ctx.settings;

		config.set("cheevos_hardcore_mode_enable", false);
		config.set("netplay_ip_port", netplayPort(ctx, netplay));
		config.set("netplay_nickname", nickname(ctx, netplay));

		if (auto frames = s.get("netplay.frames"))
			config.set("netplay_input_latency_frames_min", *frames);

		switch (netplay.mode)
		{
		case Netplay::Mode::Host:
			config.set("netplay_start_as_spectator", false);
			config.set("netplay_password", s.getString("netplay.password"));
			config.set("netplay_spectate_password", s.getString("netplay.spectatepassword"));
			break;
		case Netplay::Mode::Client:
			config.set("netplay_start_as_spectator", false);
			config.set("netplay_ip_address", netplay.host);
			config.set("netplay_password", netplay.password);
			break;
		case Netplay::Mode::Spectator:
			config.set("netplay_start_as_spectator", true);
			config.set("netplay_ip_address", netplay.host);
			config.set("netplay_spectate_password", netplay.password);
			break;
		}

		config.set("netplay_public_announce", s.getBool("netplay_public_announce", true));

		std::string relay = s.getString("netplay.relay", "none");
		config.set("netplay_use_mitm_server", relay != "none");
		if (relay != "none")
		{
			config.set("netplay_mitm_server", relay);
			if (relay == "custom")
				config.set("netplay_custom_mitm_server", s.getString("netplay.customserver"));
		}
	}

	void appendNetplayCommand(const LaunchContext& ctx, Command& cmd)
	{
		if (!ctx.netplay)
			return;

		const Netplay& netplay = *ctx.netplay;
		if (netplay.mode == Netplay::Mode::Host)
			cmd.argv.push_back("--host");
		else
			cmd.argv.insert(cmd.argv.end(), { "--connect", netplay.host });

		cmd.argv.insert(cmd.argv.end(), { "--port", std::to_string(netplayPort(ctx, netplay)) });

		if (!netplay.session.empty())
			cmd.argv.insert(cmd.argv.end(), { "--mitm-session", netplay.session });

		cmd.argv.insert(cmd.argv.end(), { "--nick", nickname(ctx, netplay) });
	}
}   // namespace es::launcher::reference::retroarch
