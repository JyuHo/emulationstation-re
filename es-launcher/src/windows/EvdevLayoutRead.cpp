// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "es-launcher/EvdevLayout.h"

// evdev only exists on Linux
std::optional<es::launcher::EvdevLayout> es::launcher::EvdevLayout::read(const std::string&)
{
	return std::nullopt;
}
