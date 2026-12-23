// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

#pragma once

#include <filesystem>
#include <string>

namespace es::launcher::reference
{
	// Map a launcher shader name ("scanlines", "crt") to the Dolphin shader name it is
	// written as. An empty setting or "none" gives an empty name, and any other value is
	// a shader the player installed, passed through unchanged.
	std::string shaderName(const std::string& value);

	// Write the built-in shaders of the launcher into <user>/Shaders. Unknown names are
	// ignored, since they refer to shaders Dolphin already has.
	void writeShader(const std::filesystem::path& user, const std::string& name);
}   // namespace es::launcher::reference
