// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 the EmulationStation-RE contributors.

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace es::launcher::reference::xemu
{
	// Xbox EEPROM language value, 0 for "auto" or an unknown setting.
	std::uint32_t languageCode(std::string_view language);

	// Writes the Xbox language into an existing 256-byte EEPROM and updates the
	// user-section checksum. Returns false when the file is missing or invalid,
	// or when the language is "auto"/unknown.
	bool patchEepromLanguage(const std::filesystem::path& eeprom, std::string_view language);
}   // namespace es::launcher::reference::xemu
