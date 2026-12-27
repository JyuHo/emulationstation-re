// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "reference/ConfigFile.h"

#include <string_view>

namespace es::launcher::reference::retroarch::detail
{
	// Copy a boolean setting to a retroarch.cfg key. The setting name is separate from
	// the config key because ES and RetroArch name the same option differently.
	inline void setBoolFromSetting(const LaunchContext& ctx, ConfigFile& config, std::string_view key, std::string_view setting, bool fallback)
	{
		config.set(key, ctx.settings.getBool(setting, fallback));
	}
}   // namespace es::launcher::reference::retroarch::detail
