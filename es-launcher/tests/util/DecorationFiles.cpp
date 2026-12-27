// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "util/DecorationFiles.h"

#include "es_rust.h"
#include "utils/RustText.h"

namespace es::launcher::decorations::files
{
	namespace fs = std::filesystem;
	using Utils::RustText::append;
	using Utils::RustText::view;

	std::optional<fs::path> childNoCase(const fs::path& dir, const std::string& name)
	{
		std::string path;
		if (!es_decoration_child(view(dir.native()), view(name), &path, append))
			return std::nullopt;
		return path;
	}

	std::optional<fs::path> overlayIn(const fs::path& dir, const std::string& name, Kind kind)
	{
		std::string path;
		if (!es_decoration_overlay(view(dir.native()), view(name), kind == Kind::Image, &path, append))
			return std::nullopt;
		return path;
	}
}   // namespace es::launcher::decorations::files
