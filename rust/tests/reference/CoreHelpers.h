// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "reference/Cores.h"

#include <string>
#include <string_view>
#include <utility>

namespace es::launcher::reference::retroarch::detail
{
	// no decoration around the game: widescreen hacks need the whole screen
	inline bool noBezel(const LaunchContext& ctx)
	{
		auto bezel = ctx.settings.get("bezel");
		return !bezel || *bezel == "none";
	}

	// "none", "h" or "both" -> horizontal and vertical overscan crop; the default crops
	// eight lines vertically, as the NES cores expect.
	inline std::pair<std::string, std::string> nesOverscan(const std::string& crop)
	{
		if (crop == "none")
			return { "0", "0" };
		if (crop == "h")
			return { "8", "0" };
		if (crop == "both")
			return { "8", "8" };
		return { "0", "8" };
	}

	// core option key = setting with the same name, else fallback
	inline void option(const LaunchContext& ctx, ConfigFile& options, std::string_view key, std::string_view fallback)
	{
		options.set(key, settingOr(ctx, key, fallback));
	}

	// core option key = settingKey, else fallback
	inline void option(const LaunchContext& ctx, ConfigFile& options, std::string_view key, std::string_view settingKey, std::string_view fallback)
	{
		options.set(key, settingOr(ctx, settingKey, fallback));
	}
}   // namespace es::launcher::reference::retroarch::detail
