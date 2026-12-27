// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/nes.rs replaced.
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
		// ---------------------------------------------------------------------------------------------

		class Fceumm : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("fceumm_zapper_mode", "mouse");
				option(ctx, o, "fceumm_show_crosshair", "disabled");
				option(ctx, o, "fceumm_nospritelimit", "enabled");

				auto [h, v] = nesOverscan(settingOr(ctx, "fceumm_cropoverscan", ""));

				o.set("fceumm_overscan_h_left", h);
				o.set("fceumm_overscan_h_right", h);
				o.set("fceumm_overscan_v_top", v);
				o.set("fceumm_overscan_v_bottom", v);

				std::string palette = settingOr(ctx, "fceumm_palette", "default");
				o.set("fceumm_palette", palette == "nintendo-vc" ? "wii-vc" : palette);

				option(ctx, o, "fceumm_ntsc_filter", "disabled");
				option(ctx, o, "fceumm_sndquality", "Low");
				option(ctx, o, "fceumm_overclocking", "disabled");
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				if (player == 1)
					return settingOr(ctx, "controller1_nes", "1");
				if (player == 2)
					return settingOr(ctx, "controller2_nes", "1");
				return std::nullopt;
			}
		};

		class Nestopia : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("nestopia_zapper_device", "mouse");
				option(ctx, o, "nestopia_show_crosshair", "disabled");
				option(ctx, o, "nestopia_nospritelimit", "enabled");

				auto [h, v] = nesOverscan(settingOr(ctx, "nestopia_cropoverscan", ""));
				o.set("nestopia_overscan_h_left", h);
				o.set("nestopia_overscan_h_right", h);
				o.set("nestopia_overscan_v_top", v);
				o.set("nestopia_overscan_v_bottom", v);

				option(ctx, o, "nestopia_palette", "consumer");
				option(ctx, o, "nestopia_blargg_ntsc_filter", "disabled");

				std::string adapter = settingOr(ctx, "nestopia_select_adapter", "automatic");
				o.set("nestopia_select_adapter", adapter == "automatic" ? "auto" : adapter);
			}
		};

		class Snes9x : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "snes9x_reduce_sprite_flicker", "reduce_sprite_flicker", "enabled");
				option(ctx, o, "snes9x_overclock_cycles", "reduce_slowdown", "disabled");
				option(ctx, o, "snes9x_overclock_superfx", "overclock_superfx", "100%");
				option(ctx, o, "snes9x_hires_blend", "hires_blend", "disabled");
				option(ctx, o, "snes9x_blargg", "snes9x_blargg_filter", "disabled");
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				if (player == 1)
					return settingOr(ctx, "controller1_snes9x", "1");
				if (player == 2)
				{
					// more than two pads: plug the multitap in port 2
					std::string fallback = ctx.controllers.size() > 2 ? "257" : "1";
					return settingOr(ctx, "controller2_snes9x", fallback);
				}
				if (player == 3)
					return settingOr(ctx, "controller3_snes9x", "1");
				return std::nullopt;
			}
		};

		class Bsnes : public Core
		{
		  public:
			explicit Bsnes(bool hd)
			    : mHd(hd) {}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				const std::string& system = ctx.game.system;

				if (!mHd)
					option(ctx, o, "bsnes_video_filter", "None");

				// HD Mode 7 (bsnes_hd only)
				if (mHd && (system == "snes" || system == "snes-msu1"))
				{
					option(ctx, o, "bsnes_mode7_scale", "disable");
					option(ctx, o, "bsnes_mode7_supersample", "none");
					option(ctx, o, "bsnes_mode7_wsMode", "none");
				}

				if (system == "sgb-msu1")
				{
					option(ctx, o, "bsnes_sgb_bios", "SGB1.sfc");
					if (!mHd)
						option(ctx, o, "bsnes_hide_sgb_border", "OFF");
				}
			}

		  private:
			bool mHd;
		};
	}   // namespace

	void addNesSnesCores(CoreMap& cores)
	{
		cores.emplace("fceumm", std::make_unique<Fceumm>());
		cores.emplace("snes9x", std::make_unique<Snes9x>());
		cores.emplace("nestopia", std::make_unique<Nestopia>());
		cores.emplace("bsnes", std::make_unique<Bsnes>(false));
		cores.emplace("bsnes_hd", std::make_unique<Bsnes>(true));
		cores.emplace("bsnes_hd_beta", std::make_unique<Bsnes>(true));
	}

}   // namespace es::launcher::reference::retroarch
