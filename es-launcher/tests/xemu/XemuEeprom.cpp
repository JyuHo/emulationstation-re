// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 the EmulationStation-RE contributors.

// The language of the Xbox, when it is not the one of the game that starts. The
// work is done in Rust: rust/es-utils/src/xbox.rs.

#include "xemu/XemuEeprom.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace es::launcher::xemu
{
	using Utils::RustText::view;

	std::uint32_t languageCode(std::string_view language)
	{
		return es_xbox_language(view(language));
	}

	bool patchEepromLanguage(const std::filesystem::path& eeprom, std::string_view language)
	{
		return es_xbox_set_language(view(eeprom.native()), view(language));
	}
}   // namespace es::launcher::xemu
