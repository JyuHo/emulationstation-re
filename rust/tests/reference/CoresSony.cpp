// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores/sony.rs replaced.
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
		static std::optional<std::string> psxDevice(const LaunchContext& ctx, std::string_view key1, std::string_view key2, int player)
		{
			if (player == 1)
				return ctx.settings.get(key1);
			if (player == 2)
				return ctx.settings.get(key2);
			return std::nullopt;
		}

		// the digital pad ("1") takes the left stick on its d-pad, the analog ones read the sticks
		static int psxAnalogDpadMode(const std::string& device)
		{
			return device == "1" ? 1 : 0;
		}

		class Swanstation : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				std::string renderer = "Auto";
				if (ctx.settings.getBool("gpu_software"))
					renderer = "Software";
				else if (auto backend = ctx.settings.get("gfxbackend"))
				{
					if (*backend == "vulkan")
						renderer = "Vulkan";
					else if (*backend == "gl" || *backend == "glcore")
						renderer = "OpenGL";
				}
				o.set("swanstation_GPU_Renderer", renderer);

				option(ctx, o, "swanstation_BIOS_PatchFastBoot", "swanstation_PatchFastBoot", "false");
				option(ctx, o, "swanstation_GPU_ResolutionScale", "swanstation_resolution_scale", "1");
				option(ctx, o, "swanstation_GPU_PGXPEnable", "swanstation_pgxp", "true");
				option(ctx, o, "swanstation_GPU_MSAA", "swanstation_antialiasing", "1");
				option(ctx, o, "swanstation_GPU_TextureFilter", "swanstation_texture_filtering", "Nearest");

				bool wide = settingOr(ctx, "swanstation_widescreen_hack", "") == "true" && settingOr(ctx, "ratio", "") == "16/9" && noBezel(ctx);
				o.set("swanstation_GPU_WidescreenHack", wide ? "true" : "false");
				o.set("swanstation_Display_AspectRatio", wide ? "16:9" : "4:3");

				option(ctx, o, "swanstation_Display_CropMode", "swanstation_CropMode", "Overscan");
				option(ctx, o, "swanstation_Controller_ShowCrosshair", "false");
			}

			int analogDpadMode(const LaunchContext& ctx, const Controller& pad) const override
			{
				// the analog pads of the core (261, 517) take the left stick on the d-pad
				if (auto device = deviceType(ctx, pad.player))
					return *device == "261" || *device == "517" ? 1 : 0;
				return Core::analogDpadMode(ctx, pad);
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				auto device = psxDevice(ctx, "swanstation_Controller1", "swanstation_Controller2", player);
				if (!device && (player == 1 || player == 2))
					return "1";
				return device;
			}
		};

		class MednafenPsx : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				// the software build of the core reads the same options without "_hw"
				auto set = [&](const std::string& name, std::string_view value)
				{
					o.set("beetle_psx_hw_" + name, value);
					o.set("beetle_psx_" + name, value);
				};
				auto setFromSetting = [&](const std::string& name, std::string_view fallback)
				{
					set(name, settingOr(ctx, "beetle_psx_hw_" + name, fallback));
				};

				setFromSetting("cpu_freq_scale", "100%");
				setFromSetting("skip_bios", "disabled");
				setFromSetting("internal_resolution", "1x(native)");

				bool wide = settingOr(ctx, "beetle_psx_hw_widescreen_hack", "") == "enabled" && settingOr(ctx, "ratio", "") == "16/9" && noBezel(ctx);
				set("widescreen_hack", wide ? "enabled" : "disabled");

				setFromSetting("frame_duping", "disabled");
				setFromSetting("cpu_dynarec", "disabled");
				setFromSetting("dynarec_invalidate", "full");
				setFromSetting("pgxp_mode", "disabled");
				set("analog_calibration", "enabled");

				std::string multitap = settingOr(ctx, "multitap_mednafen", "");
				bool port1 = multitap == "port1" || multitap == "port12";
				bool port2 = multitap == "port2" || multitap == "port12";
				set("enable_multitap_port1", port1 ? "enabled" : "disabled");
				set("enable_multitap_port2", port2 ? "enabled" : "disabled");
			}

			int analogDpadMode(const LaunchContext& ctx, const Controller& pad) const override
			{
				if (auto device = psxDevice(ctx, "beetle_psx_hw_Controller1", "beetle_psx_hw_Controller2", pad.player))
					return psxAnalogDpadMode(*device);
				return Core::analogDpadMode(ctx, pad);
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				return psxDevice(ctx, "beetle_psx_hw_Controller1", "beetle_psx_hw_Controller2", player);
			}
		};

		class PcsxRearmed : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				o.set("pcsx_rearmed_show_input_settings", "enabled");
				o.set("pcsx_rearmed_vibration", "enabled");
				option(ctx, o, "pcsx_rearmed_show_bios_bootlogo", "show_bios_bootlogo", "disabled");

				std::string frameskip = settingOr(ctx, "frameskip_pcsx", "0");
				if (frameskip == "0")
					o.set("pcsx_rearmed_frameskip_type", "disabled");
				else
				{
					o.set("pcsx_rearmed_frameskip_type", "fixed_interval");
					o.set("pcsx_rearmed_frameskip_interval", frameskip);
				}

				// higher resolution on ARM (NEON renderer), optionally without the main pass
				std::string neon = settingOr(ctx, "neon_enhancement", "");
				bool enhanced = neon == "enabled" || neon == "enabled_with_speedhack";
				o.set("pcsx_rearmed_neon_enhancement_enable", enhanced ? "enabled" : "disabled");
				o.set("pcsx_rearmed_neon_enhancement_no_main", neon == "enabled_with_speedhack" ? "enabled" : "disabled");

				option(ctx, o, "pcsx_rearmed_multitap", "disabled");
				option(ctx, o, "pcsx_rearmed_crosshair1", "disabled");
				option(ctx, o, "pcsx_rearmed_crosshair2", "disabled");
			}

			int analogDpadMode(const LaunchContext& ctx, const Controller& pad) const override
			{
				if (auto device = psxDevice(ctx, "controller1_pcsx", "controller2_pcsx", pad.player))
					return psxAnalogDpadMode(*device);
				return Core::analogDpadMode(ctx, pad);
			}

			std::optional<std::string> deviceType(const LaunchContext& ctx, int player) const override
			{
				return psxDevice(ctx, "controller1_pcsx", "controller2_pcsx", player);
			}
		};
		class Ppsspp : public Core
		{
		  public:
			void setCoreOptions(const LaunchContext& ctx, ConfigFile& o) const override
			{
				option(ctx, o, "ppsspp_internal_resolution", "ppsspp_resolution", "480x272");
			}

			// it needs the compatibility GL driver
			std::string defaultVideoDriver(const std::string& generic) const override
			{
				return generic == "glcore" ? "gl" : generic;
			}
		};
	}   // namespace

	void addSonyCores(CoreMap& cores)
	{
		cores.emplace("swanstation", std::make_unique<Swanstation>());
		// Beetle PSX: the hardware renderer build and the software one
		cores.emplace("mednafen_psx_hw", std::make_unique<MednafenPsx>());
		cores.emplace("mednafen_psx", std::make_unique<MednafenPsx>());
		cores.emplace("pcsx_rearmed", std::make_unique<PcsxRearmed>());
		cores.emplace("ppsspp", std::make_unique<Ppsspp>());
	}

}   // namespace es::launcher::reference::retroarch
