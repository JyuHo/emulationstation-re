// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "es-launcher/LaunchContext.h"

namespace es::launcher::util
{
	class IniFile;
}

namespace es::launcher::duckstation
{
	// Write the [GPU], [Display] and [Audio] sections of settings.ini.
	void writeVideo(const LaunchContext& ctx, util::IniFile& ini);
}   // namespace es::launcher::duckstation
