// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// A Batocera .info file is a small JSON object:
//   {"width":1920, "height":1080, "top":0, "left":240, "bottom":0, "right":240, ...}
// The game must fill the picture minus those borders. RetroArch stretches the overlay to the
// screen, so each axis is scaled on its own, as the picture is. Batocera sets the same viewport.

#include "retroarch/RetroArchBezelCutout.h"
#include "util/DecorationFiles.h"
#include "utils/RustText.h"

#include <fstream>
#include <iterator>
#include <string>

namespace es::launcher::retroarch::bezel
{
	namespace fs = std::filesystem;

	namespace
	{
		// RetroArch's ASPECT_RATIO_CUSTOM, the ratio that uses custom_viewport_*
		constexpr int customRatioIndex = 23;
	}   // namespace

	std::optional<Cutout> readCutout(const fs::path& picture)
	{
		const auto infoPath = decorations::files::childNoCase(picture.parent_path(), picture.stem().string() + ".info");
		if (!infoPath)
			return std::nullopt;

		std::ifstream file(*infoPath);
		const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

		Cutout cutout{};
		return es_cutout_parse(Utils::RustText::view(text), &cutout) ? std::optional(cutout) : std::nullopt;
	}

	bool setViewport(ConfigFile& config, const Cutout& cutout, int screenWidth, int screenHeight)
	{
		EsViewport viewport{};
		if (!es_cutout_viewport(&cutout, screenWidth, screenHeight, &viewport))
			return false;

		config.set("video_aspect_ratio_auto", false);
		config.set("aspect_ratio_index", customRatioIndex);
		config.set("custom_viewport_x", viewport.x);
		config.set("custom_viewport_y", viewport.y);
		config.set("custom_viewport_width", viewport.width);
		config.set("custom_viewport_height", viewport.height);
		// Recent RetroArch versions add the bias times the free space to custom_viewport_x/y,
		// older ones read them from the top left corner: a zero bias gives the same place in both.
		config.set("video_viewport_bias_x", "0.000000");
		config.set("video_viewport_bias_y", "0.000000");
		return true;
	}
}   // namespace es::launcher::retroarch::bezel
