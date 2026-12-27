// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The transparent part of a bezel picture, from the Batocera .info file next to it, and the
// RetroArch viewport that puts the game exactly there.

#pragma once

#include "ConfigFile.h"

#include <filesystem>
#include <optional>

namespace es::launcher::reference::retroarch::bezel
{
	// Sizes in pixels of the bezel picture: the whole picture, then the borders around the game.
	struct Cutout
	{
		int width = 0;
		int height = 0;
		int left = 0;
		int top = 0;
		int right = 0;
		int bottom = 0;
	};

	// The cutout of picture, read from picture.info; nothing without a usable file.
	std::optional<Cutout> readCutout(const std::filesystem::path& picture);

	// Sets a custom viewport over the cutout, for an overlay stretched to a screen of this size.
	// Returns false, and changes nothing, when the screen size is unknown.
	bool setViewport(ConfigFile& config, const Cutout& cutout, int screenWidth, int screenHeight);
}   // namespace es::launcher::reference::retroarch::bezel
