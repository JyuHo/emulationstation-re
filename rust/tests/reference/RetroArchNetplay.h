// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

#pragma once

#include "es-launcher/Command.h"
#include "es-launcher/LaunchContext.h"

namespace es::launcher::reference::retroarch
{
	// Add the netplay arguments of the command line: the mode, the port, the host and
	// the nickname. Does nothing when the launch is not a netplay session.
	void appendNetplayCommand(const LaunchContext& ctx, Command& cmd);
}   // namespace es::launcher::reference::retroarch
