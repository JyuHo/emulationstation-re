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
		// Flycast covers the Dreamcast and the NAOMI, Atomiswave and NAOMI 2 arcade boards.
		// The Dreamcast triggers are analog and matter to racing games, so a pad without them
		// moves the functions to the shoulders. Arcade boards get a coin button, and with the
		// service buttons enabled the stick clicks become service and test.
		class Flycast : public AnalogCore
		{
		  public:
			void adjustButtons(const LaunchContext& ctx, const Controller& pad, ButtonMap& buttons) const override
			{
				// triggers matter: without analog triggers, use the shoulder buttons
				if (ctx.game.system == "dreamcast" && pad.find("r2") == nullptr)
				{
					for (auto& [es, ra] : buttons)
					{
						if (es == "pageup")
							ra = "l2";
						else if (es == "l2")
							ra = "l";
						else if (es == "pagedown")
							ra = "r2";
						else if (es == "r2")
							ra = "r";
					}
				}

				// with the service buttons on, L3 is the service button and R3 the test button
				if (isArcade(ctx) && settingOr(ctx, "reicast_allow_service_buttons", "") == "enabled")
				{
					for (auto& [es, ra] : buttons)
					{
						if (es == "l3")
							ra = "r3";
						else if (es == "r3")
							ra = "l3";
					}
				}
			}

			// Per-player device type: the Dreamcast pad, the arcade stick, a light gun or the
			// stick-driven gamepad (device 5). The last one is mapped to a RetroPad whose left
			// stick drives the d-pad, which is the only way Flycast accepts it.
			void setConfig(const LaunchContext& ctx, ConfigFile& config) const override
			{
				if (ctx.game.system != "dreamcast")
					config.set("input_player1_select", "num5");   // coin on arcade boards

				for (int player = 1; player <= 4; ++player)
				{
					std::string p = std::to_string(player);
					std::string device = settingOr(ctx, "controller" + p + "_dc", "1");
					if (device == "5")   // gamepad driven by the left stick
					{
						config.set("input_libretro_device_p" + p, "1");
						config.set("input_player" + p + "_analog_dpad_mode", "3");
					}
					else
					{
						config.set("input_libretro_device_p" + p, device);
						config.set("input_player" + p + "_analog_dpad_mode", "0");
					}
				}
			}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				// one VMU file per game, in the saves folder
				o.set("reicast_per_content_vmus", "All VMUs");
				option(ctx, o, "reicast_enable_dsp", "reicast_dsp", "disabled");
				o.set("reicast_threaded_rendering", "enabled");
				option(ctx, o, "reicast_internal_resolution", "640x480");
				option(ctx, o, "reicast_mipmapping", "disabled");
				option(ctx, o, "reicast_anisotropic_filtering", "off");
				option(ctx, o, "reicast_alpha_sorting", "per-triangle (normal)");
				option(ctx, o, "reicast_texupscale", "1");
				option(ctx, o, "reicast_frame_skipping", "disabled");

				bool wide = settingOr(ctx, "ratio", "") == "16/9";
				o.set("reicast_widescreen_cheats", wide && settingOr(ctx, "reicast_widescreen_cheats", "") == "enabled" ? "enabled" : "disabled");
				o.set("reicast_widescreen_hack", wide && settingOr(ctx, "reicast_widescreen_hack", "") == "enabled" ? "enabled" : "disabled");

				option(ctx, o, "reicast_language", "Default");
				option(ctx, o, "reicast_region", "Default");
				option(ctx, o, "reicast_native_depth_interpolation", "disabled");

				// arcade boards: the screen orientation and the service and test buttons
				std::string rotation = "horizontal";
				if (ctx.game.system == "atomiswave")
					rotation = settingOr(ctx, "screen_rotation_atomiswave", rotation);
				else if (ctx.game.system == "naomi")
					rotation = settingOr(ctx, "screen_rotation_naomi", rotation);
				o.set("reicast_screen_rotation", rotation);
				option(ctx, o, "reicast_allow_service_buttons", "disabled");
			}

			static bool isArcade(const LaunchContext& ctx)
			{
				return ctx.game.system == "atomiswave" || ctx.game.system == "naomi" || ctx.game.system == "naomi2";
			}
		};
	}   // namespace

	void addDreamcastCores(CoreMap& cores)
	{
		cores.emplace("flycast", std::make_unique<Flycast>());
	}

}   // namespace es::launcher::reference::retroarch
