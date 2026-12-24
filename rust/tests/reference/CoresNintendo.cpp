// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/nintendo.rs replaced.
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

		// Game Boy and Game Boy Color. Gambatte is the accuracy-focused core; its palette and
		// colorization options are the ones the ES menu exposes.
		class Gambatte : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "gambatte_gb_bootloader", "gb_bootloader", "enabled");
				option(ctx, o, "gambatte_mix_frames", "gb_mix_frames", "disabled");

				const std::string& system = ctx.game.system;
				if (system == "gbc")
					option(ctx, o, "gambatte_gbc_color_correction", "gbc_color_correction", "disabled");
				else if (system == "gb")
					o.set("gambatte_gbc_color_correction", "disabled");

				if (system != "gb")
					return;

				// Colorization of Game Boy games
				std::string choice = settingOr(ctx, "gb_colorization", "GB - DMG");
				std::string colorization = "internal";
				std::string palette = "Special 1";

				if (choice == "GB - Disabled")
					colorization = "disabled";
				else if (choice == "GB - SmartColor")
					colorization = "auto";
				else if (choice == "GBC - Game Specific")
					colorization = "GBC";
				else if (choice == "custom")
					colorization = "custom";
				else if (choice != "none")
					palette = choice;

				o.set("gambatte_gb_colorization", colorization);
				o.set("gambatte_gb_internal_palette", palette);
			}
		};

		class Mgba : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("mgba_skip_bios", ctx.settings.getBool("skip_bios_mgba") ? "ON" : "OFF");
				o.set("mgba_force_gbp", ctx.settings.getBool("rumble_gain", true) ? "OFF" : "ON");

				if (ctx.game.system == "gba")
				{
					option(ctx, o, "mgba_solar_sensor_level", "solar_sensor_level", "0");
					option(ctx, o, "mgba_frameskip", "frameskip_mgba", "0");
				}

				if (ctx.game.system == "sgb")
				{
					o.set("mgba_gb_model", "Super Game Boy");
					o.set("mgba_sgb_borders", ctx.settings.getBool("sgb_borders", true) ? "ON" : "OFF");
				}
				else
					o.set("mgba_gb_model", "Autodetect");
			}
		};

		class VbaM : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				// the core's automatic hardware mode picks the wrong one: use the system
				const std::string& system = ctx.game.system;
				if (system == "gb" || system == "gbc" || system == "gba")
					o.set("vbam_gbHardware", system);

				if (system == "gb")
				{
					std::string palette = settingOr(ctx, "palettes", "black and white");
					o.set("vbam_palettes", palette == "weird colors" ? "wierd colors" : palette);
					option(ctx, o, "vbam_lcdfilter", "gbcoloroption_gb", "disabled");
				}
				else if (system == "gbc")
					option(ctx, o, "vbam_lcdfilter", "gbcoloroption_gbc", "disabled");
				else if (system == "gba")
				{
					option(ctx, o, "vbam_solarsensor", "solarsensor", "0");
					option(ctx, o, "vbam_gyro_sensitivity", "gyro_sensitivity", "10");
					option(ctx, o, "vbam_tilt_sensitivity", "tilt_sensitivity", "10");
				}
			}
		};

		class MelonDSDS : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "melonds_console_mode", "melondsds_console_mode", "ds");
				option(ctx, o, "melonds_render_mode", "melondsds_render_mode", "software");
				option(ctx, o, "melonds_opengl_resolution", "melondsds_resolution", "1");
				option(ctx, o, "melonds_opengl_better_polygons", "melondsds_poygon", "disabled");
				option(ctx, o, "melonds_opengl_filtering", "melondsds_filtering", "nearest");
				option(ctx, o, "melonds_show_cursor", "melondsds_cursor", "timeout");
				option(ctx, o, "melonds_cursor_timeout", "melondsds_cursor_timeout", "3");
				option(ctx, o, "melonds_touch_mode", "melondsds_touchmode", "auto");

				// one layout, both screens stacked
				o.set("melonds_number_of_screen_layouts", "1");
				o.set("melonds_screen_gap", "0");
				o.set("melonds_screen_layout1", "top-bottom");

				option(ctx, o, "melonds_firmware_language", "melondsds_language", "default");
				option(ctx, o, "melonds_firmware_favorite_color", "melondsds_colour", "default");
				option(ctx, o, "melonds_firmware_birth_month", "melondsds_month", "default");
				option(ctx, o, "melonds_firmware_birth_day", "melondsds_day", "default");

				option(ctx, o, "melonds_show_unsupported_features", "melondsds_show_unsupported", "disabled");
				option(ctx, o, "melonds_show_bios_warnings", "melondsds_show_bios", "disabled");
				option(ctx, o, "melonds_show_current_layout", "melondsds_show_layout", "disabled");
				option(ctx, o, "melonds_show_mic_state", "melondsds_show_mic", "disabled");
				option(ctx, o, "melonds_show_camera_state", "melondsds_show_camera", "disabled");
				option(ctx, o, "melonds_show_lid_state", "melondsds_show_lid", "disabled");
			}
		};

		class Desmume : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("desmume_pointer_device_r", "emulated");   // the stylus on the right stick
				option(ctx, o, "desmume_internal_resolution", "internal_resolution_desmume", "256x192");
				option(ctx, o, "desmume_gfx_multisampling", "multisampling", "disabled");
				option(ctx, o, "desmume_gfx_texture_smoothing", "texture_smoothing", "disabled");
				option(ctx, o, "desmume_gfx_texture_scaling", "texture_scaling", "1");
				option(ctx, o, "desmume_frameskip", "frameskip_desmume", "0");
				option(ctx, o, "desmume_screens_layout", "screens_layout", "top/bottom");
			}
		};

		// the older melonDS core (melonDS DS is MelonDSDS)
		class MelonDS : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "melonds_console_mode", "DS");
				option(ctx, o, "melonds_language", "English");
				option(ctx, o, "melonds_use_fw_settings", "disabled");
				o.set("melonds_threaded_renderer", "enabled");
				option(ctx, o, "melonds_touch_mode", "Joystick");
				option(ctx, o, "melonds_boot_directly", "enabled");

				// "Hybrid Top-Ratio3": the layout and the size of the large screen
				std::string layout = settingOr(ctx, "melonds_screen_layout", "Top/Bottom");
				std::string ratio = "2";
				if (layout.starts_with("Hybrid ") && layout.find("-Ratio") != std::string::npos)
				{
					ratio = layout.substr(layout.find("-Ratio") + 6);
					layout = layout.substr(0, layout.find("-Ratio"));
				}
				o.set("melonds_screen_layout", layout);
				o.set("melonds_hybrid_ratio", ratio);
			}
		};

		class VirtualBoy : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "vb_color_mode", "2d_color_mode", "black & red");
				option(ctx, o, "vb_anaglyph_preset", "3d_color_mode", "disabled");
			}
		};

		class PokeMini : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "pokemini_lcdfilter", "dotmatrix");
				option(ctx, o, "pokemini_lcdmode", "analog");
			}
		};

		class Mesen : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "mesen_region", "Auto");
				option(ctx, o, "mesen_screenrotation", "None");
				option(ctx, o, "mesen_ntsc_filter", "Disabled");
				option(ctx, o, "mesen_nospritelimit", "disabled");
				option(ctx, o, "mesen_palette", "Default");
				option(ctx, o, "mesen_hdpacks", "enabled");
				option(ctx, o, "mesen_fdsautoinsertdisk", "disabled");
				option(ctx, o, "mesen_fdsfastforwardload", "disabled");
				option(ctx, o, "mesen_ramstate", "All 0s (Default)");
				option(ctx, o, "mesen_overclock", "None");
				option(ctx, o, "mesen_overclock_type", "Before NMI (Recommended)");
			}
		};
	}   // namespace

	void addNintendoCores(CoreMap& cores)
	{
		cores.emplace("gambatte", std::make_unique<Gambatte>());
		cores.emplace("mgba", std::make_unique<Mgba>());
		cores.emplace("melondsds", std::make_unique<MelonDSDS>());
		cores.emplace("mesen", std::make_unique<Mesen>());
		cores.emplace("vba-m", std::make_unique<VbaM>());
		cores.emplace("vbam", std::make_unique<VbaM>());
		cores.emplace("desmume", std::make_unique<Desmume>());
		cores.emplace("melonds", std::make_unique<MelonDS>());
		cores.emplace("vb", std::make_unique<VirtualBoy>());
		cores.emplace("mednafen_vb", std::make_unique<VirtualBoy>());
		cores.emplace("pokemini", std::make_unique<PokeMini>());
	}

}   // namespace es::launcher::reference::retroarch
