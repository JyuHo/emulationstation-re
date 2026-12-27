// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/nintendo64.rs replaced.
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
		// Nintendo 64 pads (Switch Online, 8BitDo) whose buttons RetroArch must remap. Both
		// the GUID and the name have to match: adapters often share a GUID, and only the name
		// tells a real N64-shaped pad from a generic controller, whose buttons are already
		// where the RetroPad layout expects them.
		static bool isN64Pad(const Controller& pad)
		{
			static constexpr std::array guids = {
				"050000007e0500001920000001800000",
				"05000000c82d00006928000000010000",
				"030000007e0500001920000011810000",
				"05000000c82d00001930000001000000",
				"03000000c82d00001930000011010000",
			};
			static constexpr std::array names = {
				"N64 Controller",
				"Nintendo Co., Ltd. N64 Controller",
				"8BitDo N64 Modkit",
				"8BitDo 64 BT",
				"8BitDo 8BitDo 64 Bluetooth Controller",
			};
			return std::ranges::find(guids, pad.guid) != guids.end() && std::ranges::find(names, pad.name) != names.end();
		}

		// Mupen64Plus-Next and ParallelN64: Z on L1 for pads without a right trigger, and the
		// buttons moved around for Nintendo 64 pads or when the player picked an N64 layout.
		// The remap table mirrors the pad's physical layout on the SDL device: A and B swap,
		// and the C buttons take the positions of X, Y, L2, R2 and select. The option name is
		// per core ("mupen64plus-controller1"...), which is why the base class stores it.
		class N64Core : public AnalogCore
		{
		  public:
			explicit N64Core(std::string controllerOption)
			    : mControllerOption(std::move(controllerOption)) {}

			void adjustButtons(const LaunchContext& ctx, const Controller& pad, ButtonMap& buttons) const override
			{
				// Z matters: without a right trigger, put it on L1
				if (ctx.game.system == "n64" && pad.find("r2") == nullptr)
				{
					for (auto& [es, ra] : buttons)
					{
						if (es == "pageup")
							ra = "l2";
						else if (es == "l2")
							ra = "l";
					}
				}
			}

			void setConfig(const LaunchContext& ctx, ConfigFile& config) const override
			{
				static const std::pair<const char*, const char*> remap[] = {
					{ "btn_a", "1" },
					{ "btn_b", "0" },
					{ "btn_x", "23" },
					{ "btn_y", "21" },
					{ "btn_l2", "22" },
					{ "btn_r2", "20" },
					{ "btn_select", "12" },
				};

				for (const Controller& pad : ctx.controllers)
				{
					if (pad.player > 4)
						break;

					if (isN64Pad(pad) || settingOr(ctx, mControllerOption + std::to_string(pad.player), "retropad") != "retropad")
					{
						for (const auto& [button, value] : remap)
							config.set("input_player" + std::to_string(pad.player) + "_" + button, value);
					}
				}
			}

		  private:
			std::string mControllerOption;   // "<core>-controller", followed by the player number
		};

		// Mupen64Plus-Next: GLideN64 is the default plugin, and the memory pak is plugged into
		// player 1 unless the player chose otherwise. "auto_rumble" needs the core's game
		// database, which is not available to the launcher, so it falls back to the default.
		class Mupen64PlusNext : public N64Core
		{
		  public:
			Mupen64PlusNext()
			    : N64Core("mupen64plus-controller") {}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("mupen64plus-ThreadedRenderer", "True");
				o.set("mupen64plus-txHiresEnable", "True");
				option(ctx, o, "mupen64plus-43screensize", "320x240");
				option(ctx, o, "mupen64plus-169screensize", "640x360");

				// widescreen hack only when the player asked for it and for a 16/9 ratio
				bool widescreen = settingOr(ctx, "mupen64plus-aspect", "") == "16:9 adjusted" && settingOr(ctx, "ratio", "") == "16/9";
				o.set("mupen64plus-aspect", widescreen ? "16:9 adjusted" : "4:3");

				option(ctx, o, "mupen64plus-BilinearMode", "standard");
				option(ctx, o, "mupen64plus-MultiSampling", "0");
				option(ctx, o, "mupen64plus-txFilterMode", "None");
				option(ctx, o, "mupen64plus-txEnhancementMode", "None");

				for (int pak = 1; pak <= 4; ++pak)
				{
					std::string key = "mupen64plus-pak" + std::to_string(pak);
					std::string fallback = pak == 1 ? "memory" : "none";
					std::string value = settingOr(ctx, key, fallback);
					if (value == "auto_rumble")
						value = fallback;   // needs the game database, not available yet
					o.set(key, value);
				}

				option(ctx, o, "mupen64plus-rdp-plugin", "mupen64plus-rdpPlugin", "gliden64");
				option(ctx, o, "mupen64plus-rsp-plugin", "mupen64plus-rspPlugin", "hle");
				option(ctx, o, "mupen64plus-cpucore", "mupen64plus-cpuCore", "dynamic_recompiler");
				option(ctx, o, "mupen64plus-Framerate", "Original");
				option(ctx, o, "mupen64plus-parallel-rdp-upscaling", "1x");
				option(ctx, o, "mupen64plus-astick-deadzone", "mupen64plus-deadzone", "15");
				option(ctx, o, "mupen64plus-astick-sensitivity", "mupen64plus-sensitivity", "100");
			}
		};

		// ParallelN64: the 64DD needs both its hardware switch and the IPL boot device, and
		// the widescreen hint is only safe without a bezel, since the hack widens the image
		// beyond the area the decoration covers.
		class ParallelN64 : public N64Core
		{
		  public:
			ParallelN64()
			    : N64Core("parallel-n64-controller") {}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				bool dd = ctx.game.system == "n64dd";
				o.set("parallel-n64-64dd-hardware", dd ? "enabled" : "disabled");
				o.set("parallel-n64-boot-device", dd ? "64DD IPL" : "Default");

				option(ctx, o, "parallel-n64-gfxplugin", settingOr(ctx, "gfxbackend", "") == "vulkan" ? "parallel" : "gliden64");
				option(ctx, o, "parallel-n64-screensize", "320x240");
				option(ctx, o, "parallel-n64-upscaling", "1x");

				// widescreen hack only when the player asked for it, in 16/9 and without decoration
				bool wide = settingOr(ctx, "parallel-n64-aspectratiohint", "") == "widescreen" && settingOr(ctx, "ratio", "") == "16/9" && noBezel(ctx);
				o.set("parallel-n64-aspectratiohint", wide ? "widescreen" : "normal");

				option(ctx, o, "parallel-n64-filtering", "automatic");

				for (int pak = 1; pak <= 4; ++pak)
				{
					std::string key = "parallel-n64-pak" + std::to_string(pak);
					std::string fallback = pak == 1 ? "memory" : "none";
					std::string value = settingOr(ctx, key, fallback);
					if (value == "auto_rumble")
						value = fallback;   // needs the game database, not available yet
					o.set(key, value);
				}

				option(ctx, o, "parallel-n64-astick-deadzone", "parallel-n64-deadzone", "15");
				option(ctx, o, "parallel-n64-astick-sensitivity", "parallel-n64-sensitivity", "100");
			}
		};
	}   // namespace

	void addN64Cores(CoreMap& cores)
	{
		cores.emplace("mupen64plus-next", std::make_unique<Mupen64PlusNext>());
		cores.emplace("mupen64plus_next", std::make_unique<Mupen64PlusNext>());
		cores.emplace("parallel_n64", std::make_unique<ParallelN64>());
	}

}   // namespace es::launcher::reference::retroarch
