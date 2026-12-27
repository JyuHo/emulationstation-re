// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include "es-launcher/Export.h"
#include "es-launcher/LaunchContext.h"

#include <filesystem>
#include <optional>
#include <string>

namespace es::launcher
{
	// The file of a libretro core, the one that a launch would use
	ES_LAUNCHER_API std::optional<std::filesystem::path> findCore(const std::string& core, const LaunchPaths& paths);
}   // namespace es::launcher
