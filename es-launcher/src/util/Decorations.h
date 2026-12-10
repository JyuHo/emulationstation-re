// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include "es-launcher/LaunchContext.h"
#include "es-launcher/Export.h"

#include <filesystem>
#include <optional>

namespace es::launcher::decorations
{
	enum class Kind
	{
		Overlay,   // the .cfg RetroArch uses, or a bare .png
		Image,     // a .png for an external bezel window, following a .cfg reference if needed
	};

	enum class Scope
	{
		RetroArch,
		Standalone,
	};

	// The overlay of the selected decoration set for the game, then for its system, then the
	// set's default.png. AUTO uses the first installed set with a picture for the game or its
	// system, and only then a set's default.png. RetroArch prefers default, default_unglazed
	// then thebezelproject; standalone emulators prefer the bundled default_standalone set.
	ES_LAUNCHER_API std::optional<std::filesystem::path> find(const LaunchContext& ctx, Kind kind = Kind::Overlay,
	    Scope scope = Scope::RetroArch);
}   // namespace es::launcher::decorations
