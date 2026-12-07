// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_mupen64plus), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "es-launcher/LaunchContext.h"

namespace es::launcher::util
{
	class IniFile;
}

namespace es::launcher::mupen64plus
{
	// Write [Input-SDL-Control1] to [Input-SDL-Control4]: a section per pad, and an
	// unplugged section for the ports without a player.
	void writeControllers(const LaunchContext& ctx, util::IniFile& ini);
}   // namespace es::launcher::mupen64plus
