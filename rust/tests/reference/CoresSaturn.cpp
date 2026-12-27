// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/sega.rs replaced.
#include "reference/CoreBase.h"
#include "reference/CoreHelpers.h"
#include "reference/CoreRegistry.h"
#include "reference/Cores.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace es::launcher::reference::retroarch
{
	using detail::nesOverscan;
	using detail::noBezel;
	using detail::option;

	namespace
	{
		// Saturn controller type of player 1 or 2. Beetle Saturn's 3D pad is 261, YabaSanshiro's 5:
		// the option is shared, so each core reads the other's value too.
		static std::optional<std::string> saturnDevice(const LaunchContext& ctx, int player, bool yabasanshiro)
		{
			if (ctx.game.system != "saturn" || (player != 1 && player != 2))
				return std::nullopt;
			std::string device = settingOr(ctx, player == 1 ? "controller1_saturn" : "controller2_saturn", "1");
			if (yabasanshiro && device == "261")
				return "5";
			if (!yabasanshiro && device == "5")
				return "261";
			return device;
		}

		// Beetle Saturn: the crosshair follows the player's light gun setting, and the analog
		// pad's deadzone is a percentage of the stick range. The core reads the same device
		// option as YabaSanshiro, translated by saturnDevice.
		class BeetleSaturn : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "beetle_saturn_virtuagun_crosshair", "beetle-saturn_crosshair", "Off");
				o.set("beetle_saturn_analog_stick_deadzone", "15%");
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				return saturnDevice(ctx, player, false);
			}
		};

		// two ports of 6: none, port 1, port 2 or both
		static std::pair<const char*, const char*> multitapPorts(const std::string& value)
		{
			bool port1 = value == "port1" || value == "port12";
			bool port2 = value == "port2" || value == "port12";
			return { port1 ? "enabled" : "disabled", port2 ? "enabled" : "disabled" };
		}

		// YabaSanshiro: the standalone emulator's core, which keeps its own option names and
		// swaps the shoulder buttons compared to the RetroPad. It only has the compatibility
		// GL driver, so it falls back to "gl" when the generic choice was "glcore".
		class YabaSanshiro : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "yabasanshiro_resolution_mode", "resolution_mode", "original");
				option(ctx, o, "yabasanshiro_rbg_resolution_mode", "yabasanshiro_rbg_resolution", "original");
				auto [port1, port2] = multitapPorts(settingOr(ctx, "multitap_yabasanshiro", ""));
				o.set("yabasanshiro_multitap_port1", port1);
				o.set("yabasanshiro_multitap_port2", port2);
				option(ctx, o, "yabasanshiro_system_language", "yabasanshiro_language", "english");
			}

			// the core swaps the shoulder buttons
			void adjustButtons(const LaunchContext& /*ctx*/, const Controller& /*pad*/, ButtonMap& buttons) const override
			{
				for (auto& [es, ra] : buttons)
				{
					if (es == "pageup")
						ra = "r";
					else if (es == "pagedown")
						ra = "l";
				}
			}

			// it needs the compatibility GL driver
			std::string defaultVideoDriver(const std::string& generic) const override
			{
				return generic == "glcore" ? "gl" : generic;
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				return saturnDevice(ctx, player, true);
			}
		};

		// Kronos: it can reuse Beetle Saturn's save files, and its own GL driver is the core
		// profile, so a "gl" choice is upgraded to "glcore".
		class Kronos : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "kronos_resolution_mode", "kronos_resolution", "original");
				option(ctx, o, "kronos_meshmode", "disabled");
				option(ctx, o, "kronos_bandingmode", "disabled");
				option(ctx, o, "kronos_use_beetle_saves", "enabled");
				auto [port1, port2] = multitapPorts(settingOr(ctx, "kronos_multitap", ""));
				o.set("kronos_multitap_port1", port1);
				o.set("kronos_multitap_port2", port2);
				option(ctx, o, "kronos_language_id", "English");
			}

			// it needs the core GL driver
			std::string defaultVideoDriver(const std::string& generic) const override
			{
				return generic == "gl" ? "glcore" : generic;
			}
		};
	}   // namespace

	void addSaturnCores(CoreMap& cores)
	{
		cores.emplace("beetle-saturn", std::make_unique<BeetleSaturn>());
		cores.emplace("mednafen_saturn", std::make_unique<BeetleSaturn>());
		cores.emplace("yabasanshiro", std::make_unique<YabaSanshiro>());
		cores.emplace("kronos", std::make_unique<Kronos>());
	}

}   // namespace es::launcher::reference::retroarch
