// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/vice.rs replaced.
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
		class ViceX64 : public Core
		{
		  public:
			explicit ViceX64(bool forceDpad, bool scpu)
			    : m_forceDpad(forceDpad), m_scpu(scpu) {}

			void setConfig(const LaunchContext& /*ctx*/, ConfigFile& config) const override
			{
				if (!m_forceDpad)
					return;
				config.set("input_player1_analog_dpad_mode", "3");
				config.set("input_player2_analog_dpad_mode", "3");
			}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				// JiffyDOS when its ROMs are all in bios/vice: the core turns off a drive without its ROM
				std::vector<std::string> roms = { "JiffyDOS_1541-II.bin", "JiffyDOS_1571_repl310654.bin", "JiffyDOS_1581.bin" };
				if (!m_scpu)
					roms.emplace_back(settingOr(ctx, "c64_model", "").starts_with("C64SX") ? "JiffyDOS_SX-64.bin" : "JiffyDOS_C64.bin");
				bool jiffy = std::ranges::all_of(roms, [&](const std::string& rom)
				    {
				std::error_code ec;
				return std::filesystem::exists(ctx.paths.bios / "vice" / rom, ec); });
				o.set("vice_jiffydos", jiffy ? "enabled" : "disabled");

				o.set("vice_autoloadwarp", "enabled");
				o.set("vice_datasette_hotkeys", "disabled");
				o.set("vice_read_vicerc", "disabled");
				o.set("vice_Controller", "joystick");
				o.set("vice_turbo_fire", "disabled");
				static constexpr std::array<std::pair<const char*, const char*>, 26> mapping = { {
					{ "a", "---" },
					{ "aspect_ratio_toggle", "---" },
					{ "b", "---" },
					{ "joyport_switch", "RETROK_F10" },
					{ "l", "RETROK_ESCAPE" },
					{ "l2", "RETROK_F11" },
					{ "l3", "SWITCH_JOYPORT" },
					{ "ld", "---" },
					{ "ll", "---" },
					{ "lr", "---" },
					{ "lu", "---" },
					{ "r", "RETROK_PAGEUP" },
					{ "r2", "RETROK_LSHIFT" },
					{ "rd", "RETROK_F7" },
					{ "reset", "---" },
					{ "rl", "RETROK_F3" },
					{ "rr", "RETROK_F5" },
					{ "ru", "RETROK_F1" },
					{ "select", "TOGGLE_VKBD" },
					{ "start", "RETROK_RETURN" },
					{ "statusbar", "RETROK_F9" },
					{ "vkbd", "RETROK_F12" },
					{ "warp_mode", "RETROK_F11" },
					{ "turbo_fire_toggle", "RETROK_RCTRL" },
					{ "x", "RETROK_RCTRL" },
					{ "y", "RETROK_SPACE" },
				} };
				for (const auto& [key, value] : mapping)
					o.set(std::string("vice_mapper_") + key, value);

				option(ctx, o, "vice_c64_model", "c64_model", "C64 PAL auto");
				option(ctx, o, "vice_aspect_ratio", "pal");
				std::string zoom = settingOr(ctx, "vice_zoom_mode", "auto_disable");
				o.set("vice_crop", zoom == "automatic" ? "auto" : zoom);
				o.set("vice_zoom_mode", "deprecated");
				option(ctx, o, "vice_external_palette", "colodore");
				option(ctx, o, "vice_retropad_options", "jump");
				option(ctx, o, "vice_joyport", "2");
				option(ctx, o, "vice_joyport_type", "1");
				option(ctx, o, "vice_ram_expansion_unit", "none");
				option(ctx, o, "vice_physical_keyboard_pass_through", "vice_keyboard_pass_through", "disabled");
			}

		  private:
			bool m_forceDpad;
			bool m_scpu;
		};

		// The other VICE cores: C128, VIC-20, Plus/4, PET. They differ in their model and palette
		// options, and in the joystick options the machine has.
		class ViceMachine : public Core
		{
		  public:
			struct Options
			{
				const char* model;   // core option
				const char* modelSetting;
				const char* modelDefault;
				const char* palette;   // core option
				const char* paletteDefault;
				bool aspect;        // vice_aspect_ratio
				bool retropad;      // vice_retropad_options
				bool joyport;       // vice_joyport (the machine has two joystick ports)
				bool joyportType;   // vice_joyport_type
				bool c128;          // JiffyDOS and the RAM expansion of the C128
			};

			explicit ViceMachine(Options options)
			    : m(options) {}

			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				if (m.c128)
				{
					std::vector<std::string> roms = { "JiffyDOS_1541-II.bin", "JiffyDOS_1571_repl310654.bin", "JiffyDOS_1581.bin",
						"JiffyDOS_C64.bin", "JiffyDOS_C128.bin" };
					bool jiffy = std::ranges::all_of(roms, [&](const std::string& rom)
					    {
					std::error_code ec;
					return std::filesystem::exists(ctx.paths.bios / "vice" / rom, ec); });
					o.set("vice_jiffydos", jiffy ? "enabled" : "disabled");
				}
				o.set("vice_autoloadwarp", "enabled");
				o.set("vice_datasette_hotkeys", "disabled");
				o.set("vice_read_vicerc", "disabled");
				o.set("vice_Controller", "joystick");
				o.set("vice_turbo_fire", "disabled");

				option(ctx, o, m.model, m.modelSetting, m.modelDefault);
				if (m.aspect)
					option(ctx, o, "vice_aspect_ratio", "pal");
				std::string zoom = settingOr(ctx, "vice_zoom_mode", "auto_disable");
				o.set("vice_crop", zoom == "automatic" ? "auto" : zoom);
				o.set("vice_zoom_mode", "deprecated");
				option(ctx, o, m.palette, m.paletteDefault);
				if (m.retropad)
					option(ctx, o, "vice_retropad_options", "disabled");
				if (m.joyport)
					option(ctx, o, "vice_joyport", "2");
				if (m.joyportType)
					option(ctx, o, "vice_joyport_type", "1");
				if (m.c128)
					option(ctx, o, "vice_c128_ram_expansion_unit", "none");
				option(ctx, o, "vice_physical_keyboard_pass_through", "vice_keyboard_pass_through", "disabled");
			}

		  private:
			Options m;
		};
	}   // namespace

	void addViceCores(CoreMap& cores)
	{
		cores.emplace("vice_x64", std::make_unique<ViceX64>(true, false));
		cores.emplace("vice_x64sc", std::make_unique<ViceX64>(false, false));
		cores.emplace("vice_xscpu64", std::make_unique<ViceX64>(false, true));
		cores.emplace("vice_x128", std::make_unique<ViceMachine>(ViceMachine::Options{ "vice_c128_model", "c128_model", "C128 PAL", "vice_external_palette", "colodore", true, true, true, true, true }));
		cores.emplace("vice_xvic", std::make_unique<ViceMachine>(ViceMachine::Options{ "vice_vic20_model", "vic20_model", "VIC20 PAL auto", "vice_vic20_external_palette", "colodore_vic", true, true, false, true, false }));
		cores.emplace("vice_xplus4", std::make_unique<ViceMachine>(ViceMachine::Options{ "vice_plus4_model", "plus4_model", "PLUS4 PAL", "vice_plus4_external_palette", "colodore_ted", true, true, true, true, false }));
		cores.emplace("vice_xpet", std::make_unique<ViceMachine>(ViceMachine::Options{ "vice_pet_model", "pet_model", "8032", "vice_pet_external_palette", "default", false, false, false, false, false }));
	}

}   // namespace es::launcher::reference::retroarch
