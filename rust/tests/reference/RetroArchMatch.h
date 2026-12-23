// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include "es-launcher/LaunchContext.h"
#include "reference/ConfigFile.h"

namespace es::launcher::reference::retroarch
{
	// A match against a friend: only the two of them, without a pause that one could use
	void setMatch(const Netplay& netplay, ConfigFile& config);
}   // namespace es::launcher::reference::retroarch
