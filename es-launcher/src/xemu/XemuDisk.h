// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include <filesystem>
#include <system_error>

namespace es::launcher::xemu
{
	// Gives the player a copy of the blank hard disk of the Xbox, when there is none at this path.
	//
	// The copy is made under another name first: a full disk must not leave a part of the
	// image, that every later game would use as the disk of the player.
	bool copyHardDisk(const std::filesystem::path& blank, const std::filesystem::path& disk, std::error_code& ec);
}   // namespace es::launcher::xemu
