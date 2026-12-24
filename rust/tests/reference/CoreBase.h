// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "reference/Cores.h"

namespace es::launcher::reference::retroarch
{
	// Cores whose games read the analog stick themselves (N64, Dreamcast): they do not
	// want RetroArch to turn the stick into d-pad input as well, or the game would see
	// both at once.
	class AnalogCore : public Core
	{
	  public:
		int analogDpadMode(const LaunchContext&, const Controller&) const override
		{
			return 0;
		}
	};
}   // namespace es::launcher::reference::retroarch
