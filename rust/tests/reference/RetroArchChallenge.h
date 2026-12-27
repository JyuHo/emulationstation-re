// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include "es-launcher/LaunchContext.h"

#include <filesystem>

namespace es::launcher::reference::retroarch
{
	// Writes the configuration that RetroArch adds to the usual one during a challenge: no save state, rewind,
	// cheat or menu, saves of its own, the options of the core that everybody has, and the port where ES reads
	// the score. The settings of the player are not touched. Throws LaunchError when it cannot be written.
	std::filesystem::path writeChallengeConfig(const LaunchContext& ctx, const Challenge& challenge);
}   // namespace es::launcher::reference::retroarch
