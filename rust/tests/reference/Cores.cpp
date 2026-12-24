// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/cores.rs replaced.
#include "reference/Cores.h"

#include "reference/CoreRegistry.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <string_view>

namespace es::launcher::reference::retroarch
{
	std::string settingOr(const LaunchContext& ctx, std::string_view settingKey, std::string_view fallback)
	{
		return ctx.settings.getString(settingKey, fallback);
	}

	int Core::analogDpadMode(const LaunchContext& /*ctx*/, const Controller& pad) const
	{
		// pads whose d-pad is made of buttons or a hat get the stick on the d-pad as well
		for (const char* direction : { "up", "down", "left", "right" })
		{
			if (const InputBinding* input = pad.find(direction))
			{
				if (input->type == InputBinding::Type::Button || input->type == InputBinding::Type::Hat)
					return 1;
			}
		}
		return 0;
	}

	const Core& coreProfile(std::string_view core)
	{
		static const CoreMap profiles = []
		{
			CoreMap m;
			addNintendoCores(m);
			addNesSnesCores(m);
			addN64Cores(m);
			addDreamcastCores(m);
			addMegaDriveCores(m);
			addSaturnCores(m);
			addSonyCores(m);
			addNecCores(m);
			addArcadeCores(m);
			addAtariCores(m);
			addHomeCores(m);
			addViceCores(m);
			return m;
		}();
		static const Core generic;

		auto it = profiles.find(core);
		return it == profiles.end() ? generic : *it->second;
	}

	// "mupen64plus-next" -> "mupen64plus_next_libretro.so"
	std::string coreLibraryName(std::string_view core)
	{
		std::string name(core);
		std::ranges::replace(name, '-', '_');
		return name + "_libretro.so";
	}
}   // namespace es::launcher::reference::retroarch
