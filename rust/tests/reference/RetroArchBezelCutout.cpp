// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// A Batocera .info file is a small JSON object:
//   {"width":1920, "height":1080, "top":0, "left":240, "bottom":0, "right":240, ...}
// The game must fill the picture minus those borders. RetroArch stretches the overlay to the
// screen, so each axis is scaled on its own, as the picture is. Batocera sets the same viewport.

// The C++ code that es-launch/src/retroarch.rs replaced.
#include "RetroArchBezelCutout.h"
#include "util/DecorationFiles.h"

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

namespace es::launcher::reference::retroarch::bezel
{
	namespace fs = std::filesystem;

	namespace
	{
		// RetroArch's ASPECT_RATIO_CUSTOM, the ratio that uses custom_viewport_*
		constexpr int customRatioIndex = 23;

		// The integer after "key": in text, or nothing
		std::optional<int> readInt(const std::string& text, const std::string& key)
		{
			const size_t name = text.find("\"" + key + "\"");
			if (name == std::string::npos)
				return std::nullopt;
			const size_t colon = text.find(':', name);
			if (colon == std::string::npos)
				return std::nullopt;

			char* end = nullptr;
			const long value = std::strtol(text.c_str() + colon + 1, &end, 10);
			if (end == text.c_str() + colon + 1)
				return std::nullopt;
			return static_cast<int>(value);
		}

		// A picture with room for the game, and no border below zero
		bool usable(const Cutout& c)
		{
			return c.left >= 0 && c.top >= 0 && c.right >= 0 && c.bottom >= 0 && c.width - c.left - c.right > 0 && c.height - c.top - c.bottom > 0;
		}
	}   // namespace

	std::optional<Cutout> readCutout(const fs::path& picture)
	{
		const auto infoPath = decorations::files::childNoCase(picture.parent_path(), picture.stem().string() + ".info");
		if (!infoPath)
			return std::nullopt;

		std::ifstream file(*infoPath);
		const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

		Cutout cutout;
		for (auto [key, field] : { std::pair{ "width", &cutout.width }, { "height", &cutout.height }, { "left", &cutout.left }, { "top", &cutout.top }, { "right", &cutout.right }, { "bottom", &cutout.bottom } })
		{
			const auto value = readInt(text, key);
			if (!value)
				return std::nullopt;
			*field = *value;
		}
		return usable(cutout) ? std::optional(cutout) : std::nullopt;
	}

	bool setViewport(ConfigFile& config, const Cutout& cutout, int screenWidth, int screenHeight)
	{
		if (screenWidth <= 0 || screenHeight <= 0)
			return false;

		const double scaleX = static_cast<double>(screenWidth) / cutout.width;
		const double scaleY = static_cast<double>(screenHeight) / cutout.height;

		config.set("video_aspect_ratio_auto", false);
		config.set("aspect_ratio_index", customRatioIndex);
		config.set("custom_viewport_x", static_cast<int>(std::lround(cutout.left * scaleX)));
		config.set("custom_viewport_y", static_cast<int>(std::lround(cutout.top * scaleY)));
		config.set("custom_viewport_width", static_cast<int>(std::lround((cutout.width - cutout.left - cutout.right) * scaleX)));
		config.set("custom_viewport_height", static_cast<int>(std::lround((cutout.height - cutout.top - cutout.bottom) * scaleY)));
		// Recent RetroArch versions add the bias times the free space to custom_viewport_x/y,
		// older ones read them from the top left corner: a zero bias gives the same place in both.
		config.set("video_viewport_bias_x", "0.000000");
		config.set("video_viewport_bias_y", "0.000000");
		return true;
	}
}   // namespace es::launcher::reference::retroarch::bezel
