// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

#include "retroarch/CoreBase.h"
#include "retroarch/CoreHelpers.h"
#include "retroarch/CoreRegistry.h"
#include "retroarch/Cores.h"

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

namespace es::launcher::retroarch
{
	using detail::nesOverscan;
	using detail::noBezel;
	using detail::option;

	namespace
	{
		class Stella : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "stella_console", "auto");
				option(ctx, o, "stella_palette", "standard");
				option(ctx, o, "stella_filter", "disabled");
				option(ctx, o, "stella_crop_hoverscan", "disabled");
				option(ctx, o, "stella_crop_voverscan", "0");
				option(ctx, o, "stella_ntsc_aspect", "par");
				option(ctx, o, "stella_pal_aspect", "par");
				option(ctx, o, "stella_stereo", "auto");
				option(ctx, o, "stella_phosphor", "auto");
				option(ctx, o, "stella_phosphor_blend", "60");
				option(ctx, o, "stella_paddle_mouse_sensitivity", "10");
				option(ctx, o, "stella_paddle_joypad_sensitivity", "3");
				option(ctx, o, "stella_paddle_analog_sensitivity", "20");
				option(ctx, o, "stella_paddle_analog_deadzone", "15");
				option(ctx, o, "stella_paddle_analog_absolute", "disabled");
				option(ctx, o, "stella_reload", "off");
			}
		};

		// hatariB, the newer Atari ST core
		class Hatarib : public Core
		{
			static std::string extension(const LaunchContext& ctx)
			{
				std::string ext = ctx.game.rom.extension().string();
				std::ranges::transform(ext, ext.begin(), [](unsigned char c)
				    { return static_cast<char>(std::tolower(c)); });
				return ext;
			}

			static bool hardDisk(const LaunchContext& ctx)
			{
				std::string ext = extension(ctx);
				return ext == ".hd" || ext == ".gemdos";
			}

		  public:
			// a hard disk is not given as the content: the core finds it in its system folder
			std::filesystem::path romArgument(const LaunchContext& ctx) const override
			{
				return hardDisk(ctx) ? std::filesystem::path() : ctx.game.rom;
			}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("hatarib_statusbar", "0");
				o.set("hatarib_fast_floppy", "1");
				o.set("hatarib_show_welcome", "0");
				o.set("hatarib_tos", "<etos1024k>");
				option(ctx, o, "hatarib_machine", "0");
				option(ctx, o, "hatarib_emutos_region", "hatarib_language", "-1");
				option(ctx, o, "hatarib_monitor", "1");
				option(ctx, o, "hatarib_cpu", "-1");
				option(ctx, o, "hatarib_cpu_clock", "-1");
				option(ctx, o, "hatarib_memory", "1024");
				option(ctx, o, "hatarib_pause_osk", "hatarib_pause", "2");
				option(ctx, o, "hatarib_aspect", "hatarib_ratio", "0");
				option(ctx, o, "hatarib_borders", "0");

				// RetroArch only lets the core open hard disks in its system folder (the BIOS
				// folder): bios/hatarib/hdd is a link to the game
				std::filesystem::path link = ctx.paths.bios / "hatarib" / "hdd";
				std::error_code ec;
				std::filesystem::remove(link, ec);
				if (hardDisk(ctx))
				{
					std::filesystem::create_directories(link.parent_path(), ec);
					std::filesystem::create_symlink(ctx.game.rom, link, ec);
					o.set("hatarib_hardimg", "hatarib/hdd");
					o.set("hatarib_hardboot", "1");
					if (extension(ctx) == ".hd")
					{
						std::string drive = settingOr(ctx, "hatarib_drive", "");
						o.set("hatarib_hardtype", drive == "ACSI" ? "2" : drive == "SCSI" ? "3"
						                                                                  : "4");
						o.set("hatarib_hard_readonly", "1");
					}
					else
					{
						o.set("hatarib_hardtype", "0");
						o.set("hatarib_hard_readonly", "0");
					}
				}
				else
				{
					o.remove("hatarib_hardimg");
					o.set("hatarib_hardtype", "0");
					o.set("hatarib_hardboot", "0");
					o.set("hatarib_hard_readonly", "1");
				}
			}
		};

		class Handy : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& /*ctx*/, ConfigFile& o) const override
			{
				// a rotated start crashes the core
				o.set("handy_rot", "None");
			}
		};

		class VirtualJaguar : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "virtualjaguar_usefastblitter", "usefastblitter", "enabled");
				option(ctx, o, "virtualjaguar_bios", "bios_vj", "enabled");
				option(ctx, o, "virtualjaguar_internal_resolution", "1x");
			}
		};

		class Opera : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("opera_dsp_threaded", "enabled");
				option(ctx, o, "opera_high_resolution", "high_resolution", "enabled");
				option(ctx, o, "opera_cpu_overclock", "cpu_overclock", "1.0x (12.50Mhz)");
				option(ctx, o, "opera_active_devices", "active_devices", "1");

				// games on several discs share their NVRAM
				std::string storage = settingOr(ctx, "opera_nvram_storage", "");
				if (storage.empty())
				{
					std::string rom = ctx.game.rom.string();
					std::ranges::transform(rom, rom.begin(), [](unsigned char c)
					    { return static_cast<char>(std::tolower(c)); });
					storage = rom.find("disc") != std::string::npos ? "shared" : "per game";
				}
				o.set("opera_nvram_storage", storage);
			}
		};

		// Atari 800 and 5200
		class Atari800 : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				if (ctx.game.system != "atari800")
				{
					o.set("atari800_system", "5200");
					option(ctx, o, "atari800_opt2", "disabled");   // joystick hack (Robotron)
					return;
				}
				option(ctx, o, "atari800_system", "800XL (64K)");
				option(ctx, o, "atari800_ntscpal", "NTSC");
				option(ctx, o, "atari800_sioaccel", "enabled");
				std::string legacy = settingOr(ctx, "atari800_artifacting", "") == "enabled" ? "blue/brown 1" : "none";
				option(ctx, o, "atari800_artifacting_mode", legacy);
				if (auto resolution = ctx.settings.get("atari800_resolution"))
					o.set("atari800_resolution", *resolution);
				option(ctx, o, "atari800_internalbasic", "disabled");
			}

			// the Atari joystick
			std::optional<std::string> deviceType(const LaunchContext& /*ctx*/, int player) const override
			{
				if (player == 1 || player == 2)
					return "513";
				return std::nullopt;
			}
		};
	}   // namespace

	void addAtariCores(CoreMap& cores)
	{
		cores.emplace("stella", std::make_unique<Stella>());
		cores.emplace("hatarib", std::make_unique<Hatarib>());
		cores.emplace("handy", std::make_unique<Handy>());
		cores.emplace("virtualjaguar", std::make_unique<VirtualJaguar>());
		cores.emplace("opera", std::make_unique<Opera>());
		cores.emplace("atari800", std::make_unique<Atari800>());
	}

}   // namespace es::launcher::retroarch
