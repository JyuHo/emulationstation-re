// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/arcade.rs replaced.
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
		// Arcade machines have no console pad: the select button inserts a coin, which every
		// arcade core expects on the same input. The games' own test and service menus stay
		// reachable from RetroArch's menu.
		class ArcadeCore : public Core
		{
		  public:
			void setConfig(const LaunchContext& /*ctx*/, ConfigFile& config) const override
			{
				config.set("input_player1_select", "num5");
			}
		};

		class Fbneo : public ArcadeCore
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("fbneo-diagnostic-input", "Start + L + R");
				// RetroAchievements in hardcore mode need the original romsets
				o.set("fbneo-allow-patched-romsets", "disabled");
				option(ctx, o, "fbneo-cpu-speed-adjust", "100%");

				std::string frameskip = settingOr(ctx, "fbneo-frameskip", "0");
				o.set("fbneo-frameskip-type", frameskip != "0" ? "Fixed" : "disabled");
				o.set("fbneo-fixed-frameskip", frameskip);

				// light guns are left out: the games that can use one get the joystick
				std::string game = ctx.game.rom.stem().string();
				o.set("fbneo-dipswitch-" + game + "-Controls", "Joystick");

				if (ctx.game.system == "neogeo")
				{
					// the Universe BIOS, unless the player chose a console or a region
					static const std::map<std::string, std::string, std::less<>> bios = {
						{ "MVS Asia/Europe", "MVS Asia/Europe ver. 5 (1 slot)" },
						{ "MVS USA", "MVS USA ver. 5 (2 slot)" },
						{ "MVS Japan", "MVS Japan ver. 5 (? slot)" },
						{ "AES World", "AES World" },
						{ "AES Asia", "AES World" },
						{ "AES Japan", "AES Japan" },
					};
					auto it = bios.find(settingOr(ctx, "fbneo-neogeo-mode-switch", ""));
					if (it != bios.end())
					{
						o.set("fbneo-neogeo-mode", "DIPSWITCH");
						o.set("fbneo-dipswitch-" + game + "-BIOS", it->second);
					}
					else
						o.set("fbneo-neogeo-mode", "UNIBIOS");
					option(ctx, o, "fbneo-memcard-mode", "per-game");
				}
			}

			std::vector<std::string> commandArguments(const LaunchContext& ctx) const override
			{
				if (ctx.game.system == "neogeocd")
					return { "--subsystem", "neocd" };
				return {};
			}
		};

		// MAME 2003-Plus: the disclaimers and warnings are skipped because the launcher starts
		// straight into the game, and the mouse is the light gun, whose trigger is emulated by
		// the pad's buttons. Tate mode follows the display rotation chosen in ES.
		class Mame2003Plus : public ArcadeCore
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("mame2003-plus_skip_disclaimer", "enabled");
				o.set("mame2003-plus_skip_warnings", "enabled");
				option(ctx, o, "mame2003-plus_frameskip", "disabled");
				option(ctx, o, "mame2003-plus_vector_resolution", "1024x768");
				option(ctx, o, "mame2003-plus_input_interface", "retropad");
				option(ctx, o, "mame2003-plus_tate_mode", "disabled");
				option(ctx, o, "mame2003-plus_neogeo_bios", "unibios33");
				// light guns are left out: the mouse drives the guns
				o.set("mame2003-plus_xy_device", "mouse");
			}
		};

		class Neocd : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "neocd_region", "Japan");
				option(ctx, o, "neocd_bios", "neocd_z.rom (CDZ)");
				o.set("neocd_per_content_saves", ctx.settings.getBool("neocd_per_content_saves", true) ? "On" : "Off");
			}
		};
	}   // namespace

	void addArcadeCores(CoreMap& cores)
	{
		cores.emplace("fbneo", std::make_unique<Fbneo>());
		// Batocera calls MAME 2003-Plus "mame078plus", the library is mame2003_plus_libretro.so
		cores.emplace("mame078plus", std::make_unique<Mame2003Plus>());
		cores.emplace("mame2003_plus", std::make_unique<Mame2003Plus>());
		cores.emplace("neocd", std::make_unique<Neocd>());
	}

}   // namespace es::launcher::reference::retroarch
