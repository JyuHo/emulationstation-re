// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro/cores/), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "reference/Cores.h"

#include <functional>
#include <map>
#include <memory>
#include <string>

namespace es::launcher::reference::retroarch
{
	// Core name -> its profile. Each family registers the names it answers to, both the
	// Batocera names and the library names.
	using CoreMap = std::map<std::string, std::unique_ptr<Core>, std::less<>>;

	void addNintendoCores(CoreMap& cores);
	void addNesSnesCores(CoreMap& cores);
	void addNesSnesCores(CoreMap& cores);
	void addN64Cores(CoreMap& cores);
	void addDreamcastCores(CoreMap& cores);
	void addMegaDriveCores(CoreMap& cores);
	void addSaturnCores(CoreMap& cores);
	void addSonyCores(CoreMap& cores);
	void addNecCores(CoreMap& cores);
	void addArcadeCores(CoreMap& cores);
	void addAtariCores(CoreMap& cores);
	void addHomeCores(CoreMap& cores);
	void addViceCores(CoreMap& cores);
}   // namespace es::launcher::reference::retroarch
