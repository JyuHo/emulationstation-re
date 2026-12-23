// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "es-launcher/FindCore.h"

#include "es_rust.h"
#include "utils/RustText.h"

std::optional<std::filesystem::path> es::launcher::findCore(const std::string& core, const LaunchPaths& paths)
{
	using namespace Utils::RustText;
	std::string file;
	es_find_core(view(core), view(paths.cores.native()), &file, append);
	if (file.empty())
		return std::nullopt;
	return file;
}
