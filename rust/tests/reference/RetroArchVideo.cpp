// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/retroarch_video.rs replaced.
#include "reference/RetroArchGenerator.h"

#include "reference/Cores.h"
#include "reference/RetroArchBezelCutout.h"
#include "reference/RetroArchConfig.h"
#include "util/DecorationFiles.h"
#include "util/Decorations.h"
#include "util/Files.h"

#include <algorithm>
#include <array>
#include <optional>

namespace es::launcher::reference::retroarch
{
	namespace fs = std::filesystem;

	namespace
	{
		// Same order as aspect_ratios[] in RetroArch's gfx/video_driver.c: the index is what
		// aspect_ratio_index expects.
		constexpr std::array ratios = {
			"4/3",
			"16/9",
			"16/10",
			"16/15",
			"21/9",
			"1/1",
			"2/1",
			"3/2",
			"3/4",
			"4/1",
			"9/16",
			"5/4",
			"6/5",
			"7/9",
			"8/3",
			"8/7",
			"19/12",
			"19/14",
			"30/17",
			"32/9",
			"config",
			"squarepixel",
			"core",
			"custom",
			"full",
		};
		constexpr int coreRatioIndex = 22;

		std::string defaultVideoDriver(Architecture arch)
		{
			// desktop GL 3.3 core on PC, GLES through the "gl" driver on the Raspberry Pi
			return arch == Architecture::X86_64 ? "glcore" : "gl";
		}

		// the player's video driver, else the default one as the core wants it
		std::string videoDriver(const LaunchContext& ctx)
		{
			if (auto driver = ctx.settings.get("gfxbackend"))
				return *driver;
			return coreProfile(ctx.core).defaultVideoDriver(defaultVideoDriver(ctx.architecture));
		}
	}   // namespace

	// Find the shader preset the launcher should pass with --set-shader. The format
	// depends on the video driver: GLSL presets for the GL driver, Slang for the others;
	// the other extension is tried as a fallback. A missing preset leaves the shader off,
	// which is why the setting is only enabled when this returns a file.
	std::optional<fs::path> RetroArchGenerator::shaderPreset(const LaunchContext& ctx)
	{
		auto name = ctx.settings.get("shaderset");
		if (!name || *name == "none")
			return std::nullopt;

		std::string driver = videoDriver(ctx);
		const char* preferred = driver == "gl" ? ".glslp" : ".slangp";
		const char* other = driver == "gl" ? ".slangp" : ".glslp";

		for (const char* extension : { preferred, other })
		{
			if (auto preset = util::findFile(*name + extension, ctx.paths.shaders))
				return preset;
		}
		return std::nullopt;
	}

	std::optional<fs::path> RetroArchGenerator::decorationOverlay(const LaunchContext& ctx)
	{
		return decorations::find(ctx, decorations::Kind::Overlay, decorations::Scope::RetroArch);
	}

	// Enable the bezel overlay found for the system. A .cfg overlay is used as it is; a
	// bare image becomes a generated overlay of one full screen picture. A picture that
	// cannot be written turns the overlay off instead of failing the launch. Unless the
	// player chose a ratio, the game goes in the cutout the picture's .info describes,
	// else the core's own aspect ratio is forced so that the cutout matches the game.
	void RetroArchGenerator::setDecoration(const LaunchContext& ctx, ConfigFile& config)
	{
		const auto decoration = decorationOverlay(ctx);
		config.set("input_overlay_enable", decoration.has_value());
		if (!decoration)
			return;

		auto overlay = decoration;

		// A bare picture: an overlay of one full screen image
		if (overlay->extension() != ".cfg")
		{
			fs::path generated = ctx.paths.configFor("retroarch") / "decoration.cfg";
			try
			{
				util::writeFileAtomically(generated, "overlays = 1\noverlay0_overlay = \"" + overlay->string() + "\"\noverlay0_full_screen = true\noverlay0_descs = 0\n");
			}
			catch (const fs::filesystem_error&)
			{
				config.set("input_overlay_enable", false);
				return;
			}
			overlay = generated;
		}

		config.set("input_overlay", overlay->string());
		config.set("input_overlay_opacity", "1.000000");
		config.set("input_overlay_hide_in_menu", true);
		config.set("input_overlay_show_inputs", 0);

		// The player's explicit ratio always wins.
		if (ctx.settings.get("ratio"))
			return;

		// A Batocera picture with a .info gives the exact place of the game in it.
		if (const auto picture = decorations::files::overlayIn(decoration->parent_path(), decoration->stem().string(), decorations::Kind::Image))
		{
			if (const auto cutout = bezel::readCutout(*picture); cutout && bezel::setViewport(config, *cutout, ctx.screenWidth, ctx.screenHeight))
				return;
		}

		// The Bezel Project draws its cutout for the emulated system's own ratio
		// (4:3 consoles, 3:2 Game Boy Advance, 16:9 PSP...), not for a fixed 4:3
		// picture: let the core decide.
		config.set("video_aspect_ratio_auto", false);
		config.set("aspect_ratio_index", coreRatioIndex);
	}

	// Write the video and audio keys: fullscreen at the desktop resolution, the player's
	// aspect ratio when set, and the latency options. Rewind and run-ahead are only
	// offered for cores that advertise them, since they change the emulation state. The
	// menu keys make RetroArch behave like the other emulators: one press quits and no
	// popup steals the focus, while small screens lose the widget bar.
	void RetroArchGenerator::setVideoAndAudio(const LaunchContext& ctx, ConfigFile& config)
	{
		const Settings& s = ctx.settings;

		config.set("video_driver", videoDriver(ctx));
		config.set("video_fullscreen", true);
		config.set("video_fullscreen_x", 0);   // 0: the desktop resolution
		config.set("video_fullscreen_y", 0);
		config.set("video_viewport_bias_x", "0.500000");
		config.set("video_viewport_bias_y", "0.500000");
		config.set("video_black_frame_insertion", false);

		detail::setBoolFromSetting(ctx, config, "video_smooth", "smooth", false);
		detail::setBoolFromSetting(ctx, config, "video_scale_integer", "integerscale", false);
		detail::setBoolFromSetting(ctx, config, "video_threaded", "video_threaded", false);
		detail::setBoolFromSetting(ctx, config, "vrr_runloop_enable", "vrr_runloop_enable", false);
		detail::setBoolFromSetting(ctx, config, "video_frame_delay_auto", "video_frame_delay_auto", false);

		if (auto ratio = s.get("ratio"))
		{
			auto it = std::ranges::find(ratios, *ratio);
			int index = it == ratios.end() ? coreRatioIndex : static_cast<int>(it - ratios.begin());
			config.set("video_aspect_ratio_auto", false);
			config.set("aspect_ratio_index", index);
		}
		else
			config.remove("aspect_ratio_index");

		// Rewind and run-ahead (latency reduction)
		bool rewindAndRunAhead = coreProfile(ctx.core).supportsRewindAndRunAhead(ctx);
		config.set("rewind_enable", rewindAndRunAhead && s.getBool("rewind", false));

		int runAhead = rewindAndRunAhead ? s.getInt("runahead", 0) : 0;
		bool preemptive = runAhead > 0 && s.getBool("preemptiveframes", false);
		config.set("run_ahead_enabled", runAhead > 0 && !preemptive);
		config.set("preemptive_frames_enable", preemptive);
		config.set("run_ahead_frames", runAhead);
		config.set("run_ahead_secondary_instance", runAhead > 0 && s.getBool("secondinstance", false));

		// Shader preset, passed with --set-shader; "none" turns off the one the player set in RetroArch
		if (auto shader = s.get("shaderset"))
			config.set("video_shader_enable", *shader != "none" && shaderPreset(ctx).has_value());

		// Video filter (software rendered cores only): "none" turns off the one the player set in RetroArch
		if (auto filter = s.get("videofilters"))
		{
			if (*filter == "none")
				config.set("video_filter", "");
			else if (auto path = util::findFile(*filter + ".filt", ctx.paths.videoFilters))
				config.set("video_filter", path->string());
		}
		else
			config.remove("video_filter");

		if (auto driver = s.get("audio_driver"))
			config.set("audio_driver", *driver);
		if (auto latency = s.get("audio_latency"))
			config.set("audio_latency", *latency);

		// behave like the other emulators: one press quits, no popups, no pause when ES has focus
		config.set("quit_press_twice", false);
		config.set("pause_nonactive", false);
		config.set("menu_show_load_content_animation", false);
		config.set("menu_show_restart_retroarch", false);
		config.set("load_dummy_on_core_shutdown", false);
		config.set("builtin_imageviewer_enable", false);
		config.set("video_font_enable", true);
		config.set("notification_show_remap_load", false);

		// small screens (handhelds): no menu widgets
		bool smallScreen = ctx.screenWidth > 0 && ctx.screenHeight > 0 && (ctx.screenWidth < 480 || ctx.screenHeight < 480);
		config.set("menu_enable_widgets", !smallScreen);
	}
}   // namespace es::launcher::reference::retroarch
