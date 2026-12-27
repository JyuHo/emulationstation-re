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
		// Pads shaped like a Mega Drive controller (8BitDo M30 and its clones). As with the
		// N64 pads, the GUID alone is not enough: the same adapter GUID appears with different
		// names, and only the matching name means the six-button layout.
		static bool isMegaDrivePad(const Controller& pad)
		{
			static constexpr std::array guids = {
				"05000000c82d00005106000000010000",
				"03000000c82d00000650000011010000",
				"050000005e0400008e02000030110000",
				"03000000c82d00000150000011010000",
				"05000000c82d00000151000000010000",
				"0500000049190000020400001b010000",
			};
			static constexpr std::array names = {
				"8BitDo M30 gamepad",
				"8Bitdo  8BitDo M30 gamepad",
				"8BitDo M30 Modkit",
				"8Bitdo  8BitDo M30 Modkit",
				"Retro Bit Bluetooth Controller",
			};
			return std::ranges::find(guids, pad.guid) != guids.end() && std::ranges::find(names, pad.name) != names.end();
		}

		// Genesis Plus GX and PicoDrive: the Mega Drive layout for those pads, or when the
		// player picked it (<prefix>_controller<N>_mapping, players 1 to 4). The remap puts
		// A, B and C on the pad's south, east and west buttons, and X, Y, Z on the shoulders
		// and the extra buttons, which is where a six-button pad has them.
		class MegaDriveCore : public Core
		{
		  public:
			explicit MegaDriveCore(std::array<const char*, 4> mappingOptions)
			    : mMappingOptions(mappingOptions) {}

			void setConfig(const LaunchContext& ctx, ConfigFile& config) const override
			{
				static const std::pair<const char*, const char*> remap[] = {
					{ "btn_a", "0" },
					{ "btn_b", "1" },
					{ "btn_x", "9" },
					{ "btn_y", "10" },
					{ "btn_l", "11" },
					{ "btn_r", "8" },
				};

				for (const Controller& pad : ctx.controllers)
				{
					if (pad.player < 1 || pad.player > 4)
						continue;

					if (isMegaDrivePad(pad) || settingOr(ctx, mMappingOptions[pad.player - 1], "retropad") != "retropad")
					{
						for (const auto& [button, value] : remap)
							config.set("input_player" + std::to_string(pad.player) + "_" + button, value);
					}
				}
			}

		  private:
			std::array<const char*, 4> mMappingOptions;
		};

		static bool isMegaDrive(const LaunchContext& ctx)
		{
			return ctx.game.system == "megadrive" || ctx.game.system == "genesis";
		}

		static bool isMegaCD(const LaunchContext& ctx)
		{
			return ctx.game.system == "megacd" || ctx.game.system == "segacd";
		}

		// Genesis Plus GX covers the Mega Drive, Mega-CD, Master System, Game Gear and SG-1000.
		// The NTSC filter and the light gun cursor have separate settings for the Mega Drive
		// and the Master System, so both names are resolved per system. MSU-MD games need the
		// Mega-CD add-on for their CD audio, played a little quieter than the real add-on.
		class GenesisPlusGX : public MegaDriveCore
		{
		  public:
			explicit GenesisPlusGX(bool masterSystemPads)
			    : MegaDriveCore({ "gx_controller1_mapping", "gx_controller2_mapping", "gx_controller3_mapping", "gx_controller4_mapping" }), mMasterSystemPads(masterSystemPads)
			{
			}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				const std::string& system = ctx.game.system;
				bool msu = system == "megadrive-msu";

				o.set("genesis_plus_gx_system_bram", "per game");   // one backup RAM file per game
				option(ctx, o, "genesis_plus_gx_region_detect", "gpgx_region", "auto");
				option(ctx, o, "genesis_plus_gx_no_sprite_limit", "gpgx_no_sprite_limit", "disabled");

				std::string ntsc = "disabled";
				if (isMegaDrive(ctx))
					ntsc = settingOr(ctx, "gpgx_blargg_filter_md", "disabled");
				else if (system == "mastersystem")
					ntsc = settingOr(ctx, "gpgx_blargg_filter_ms", "disabled");
				o.set("genesis_plus_gx_blargg_ntsc_filter", ntsc);

				std::string cursor = "disabled";
				if (isMegaDrive(ctx))
					cursor = settingOr(ctx, "gun_cursor_md", "disabled");
				else if (system == "mastersystem")
					cursor = settingOr(ctx, "gun_cursor_ms", "disabled");
				o.set("genesis_plus_gx_gun_cursor", cursor);

				option(ctx, o, "genesis_plus_gx_ym2612", "gpgx_fm", "mame (ym2612)");
				std::string ym2413 = settingOr(ctx, "ym2413", "automatic");
				o.set("genesis_plus_gx_ym2413", ym2413 == "automatic" ? "auto" : ym2413);

				option(ctx, o, "genesis_plus_gx_lcd_filter", "lcd_filter", "disabled");
				option(ctx, o, "genesis_plus_gx_gg_extra", "gg_extra", "disabled");

				// MSU-MD needs the Mega-CD add-on, and its CD audio is louder than the Mega-CD's
				option(ctx, o, "genesis_plus_gx_add_on", "gpgx_cd_add_on", msu ? "sega/mega cd" : "auto");
				option(ctx, o, "genesis_plus_gx_cdda_volume", "gpgx_cdda_volume", msu ? "70" : "100");
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				if (player != 1 && player != 2)
					return std::nullopt;
				if (isMegaDrive(ctx))   // 513: six button pad
					return settingOr(ctx, player == 1 ? "controller1_md" : "controller2_md", "513");
				if (mMasterSystemPads && ctx.game.system == "mastersystem")
					return settingOr(ctx, player == 1 ? "controller1_ms" : "controller2_ms", "769");
				return std::nullopt;
			}

		  private:
			bool mMasterSystemPads;   // the Master System controller types: not the expanded build
		};

		// PicoDrive: the accurate renderer and the 6-button pad are the safest defaults. The
		// Backup RAM cartridge is only enabled for Mega-CD games, which use it to save, and
		// rewind is off for the 32X, whose two CPUs do not support it.
		class PicoDrive : public MegaDriveCore
		{
		  public:
			PicoDrive()
			    : MegaDriveCore({ "pd_controller1_mapping", "pd_controller2_mapping", "pd_controller3_mapping", "pd_controller4_mapping" }) {}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "picodrive_sprlim", "enabled");
				option(ctx, o, "picodrive_renderer", "accurate");
				option(ctx, o, "picodrive_input1", "picodrive_controller1", "6 button pad");
				option(ctx, o, "picodrive_input2", "picodrive_controller2", "6 button pad");
				// the Backup RAM cartridge, for the Mega-CD games that save on it (Shining Force CD)
				o.set("picodrive_ramcart", isMegaCD(ctx) ? "enabled" : "disabled");
			}

			bool supportsRewindAndRunAhead(const LaunchContext& ctx) const override
			{
				return ctx.game.system != "sega32x";
			}
		};
	}   // namespace

	void addMegaDriveCores(CoreMap& cores)
	{
		// Batocera's names, then the libraries' (genesis_plus_gx_libretro.so...)
		cores.emplace("genesisplusgx", std::make_unique<GenesisPlusGX>(true));
		cores.emplace("genesis_plus_gx", std::make_unique<GenesisPlusGX>(true));
		cores.emplace("genesisplusgx-expanded", std::make_unique<GenesisPlusGX>(false));
		cores.emplace("genesis_plus_gx_expanded", std::make_unique<GenesisPlusGX>(false));
		cores.emplace("picodrive", std::make_unique<PicoDrive>());
	}

}   // namespace es::launcher::reference::retroarch
