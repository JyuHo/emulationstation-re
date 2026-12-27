// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The file side of the decoration lookup: names matched without case, and the
// picture or overlay of one name in one folder. Decorations.cpp decides which
// folders and names to try.

#pragma once

#include "Decorations.h"

#include <filesystem>
#include <optional>
#include <string>

namespace es::launcher::reference::decorations::files
{
	// The child of dir called name, whatever the case of its letters.
	std::optional<std::filesystem::path> childNoCase(const std::filesystem::path& dir, const std::string& name);

	// The overlay called name in dir. An image is name.png, or the picture a name.cfg
	// overlay refers to; an overlay is name.cfg, else name.png.
	std::optional<std::filesystem::path> overlayIn(const std::filesystem::path& dir, const std::string& name, Kind kind);
}   // namespace es::launcher::reference::decorations::files
