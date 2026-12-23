// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/duckstation.rs replaced.
#include "reference/DuckStationVideo.h"

#include "reference/DuckStationGenerator.h"

#include "util/Decorations.h"
#include "util/IniFile.h"

#include <string>

namespace es::launcher::reference
{
	using util::IniFile;

	namespace
	{
		const char* boolString(bool value)
		{
			return value ? "true" : "false";
		}

		// Stretch To Fill: the game covers the whole screen, whatever its ratio
		bool stretched(const Settings& s)
		{
			return s.getBool("duckstation_stretch", false) || s.getString("duckstation_ratio") == "Auto (Match Window)";
		}
	}   // namespace

	std::filesystem::path DuckStationGenerator::bezelOverlay(const LaunchContext& ctx)
	{
		if (stretched(ctx.settings))
			return {};
		return decorations::find(ctx, decorations::Kind::Image, decorations::Scope::Standalone).value_or(std::filesystem::path());
	}

	void writeVideo(const LaunchContext& ctx, IniFile& ini)
	{
		const Settings& s = ctx.settings;

		// [GPU]: the renderer, the internal resolution and the PGXP geometry correction,
		// which fixes the wobble of the original hardware. PGXP has four sub-options that
		// all follow the master switch, except the depth buffer, which is separate.
		ini.set("GPU", "Renderer", s.getString("duckstation_gfxbackend", "OpenGL"));
		ini.set("GPU", "ResolutionScale", s.getString("duckstation_resolution_scale", "1"));
		ini.set("GPU", "WidescreenHack", s.getString("duckstation_widescreen_hack", "false"));
		ini.set("GPU", "ForceNTSCTimings", s.getString("duckstation_60hz", "false"));
		ini.set("GPU", "TextureFilter", s.getString("duckstation_texture_filtering", "Nearest"));
		std::string pgxp = s.getString("duckstation_pgxp", "true");
		ini.set("GPU", "PGXPEnable", pgxp);
		ini.set("GPU", "PGXPCulling", pgxp);
		ini.set("GPU", "PGXPTextureCorrection", pgxp);
		ini.set("GPU", "PGXPPreserveProjFP", pgxp);
		ini.set("GPU", "PGXPDepthBuffer", s.getString("duckstation_pgxp_depth", "false"));
		ini.set("GPU", "TrueColor", s.getString("duckstation_truecolour", "false"));
		ini.set("GPU", "ScaledDithering", s.getString("duckstation_dithering", "true"));
		ini.set("GPU", "DisableInterlacing", s.getString("duckstation_interlacing", "false"));

		// Antialiasing is "4" for 4x MSAA or "4-ssaa" for 4x SSAA: the number is the
		// multisample count, and the SSAA suffix becomes per-sample shading.
		std::string antialiasing = s.getString("duckstation_antialiasing", "1");
		bool ssaa = antialiasing.find("ssaa") != std::string::npos;
		ini.set("GPU", "PerSampleShading", boolString(ssaa));
		ini.set("GPU", "Multisamples", antialiasing.substr(0, antialiasing.find('-')));
		ini.set("GPU", "ThreadedPresentation", s.getString("duckstation_threadedpresentation", "false"));

		// [Display]: the aspect ratio is either stretched to the window or kept at the
		// game's native one; a manual ratio passes through as DuckStation's own name.
		std::string ratio = s.getString("duckstation_ratio");
		if (stretched(s))
			ini.set("Display", "AspectRatio", "Stretch To Fill");
		else
			ini.set("Display", "AspectRatio", ratio.empty() ? "Auto (Game Native)" : ratio);

		ini.set("Display", "VSync", s.getString("duckstation_vsync", "false"));
		ini.set("Display", "CropMode", s.getString("duckstation_CropMode", "Overscan"));
		ini.set("Display", "ShowOSDMessages", s.getString("duckstation_osd", "false"));
		ini.set("Display", "OptimalFramePacing", s.getString("duckstation_ofp", "false"));

		// Integer scaling and smoothing are separate options, and their combination maps
		// to one DuckStation enum. When neither is set, the key is removed so that the
		// emulator keeps its own automatic choice.
		auto integer = s.get("duckstation_integer");
		auto linear = s.get("duckstation_linear");
		if (!integer && !linear)
			ini.remove("Display", "Scaling");
		else if (integer == "true")
			ini.set("Display", "Scaling", linear == "false" ? "NearestInteger" : "BilinearInteger");
		else
			ini.set("Display", "Scaling", linear == "false" ? "Nearest" : "BilinearSmooth");

		// [Audio]
		ini.set("Audio", "StretchMode", s.getString("duckstation_audio_mode", "TimeStretch"));
	}
}   // namespace es::launcher::reference
