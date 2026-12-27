// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// Folder and file names are matched without case, so a set installed with a
// different capitalisation still works. A The Bezel Project .cfg is an input
// overlay of one full-screen image: an external bezel window needs that image.

// The C++ code that es-utils/src/decorations.rs replaced.
#include "DecorationFiles.h"
#include "util/Text.h"

#include <fstream>
#include <system_error>

namespace es::launcher::reference::decorations::files
{
	namespace fs = std::filesystem;

	namespace
	{
		// The value of overlay0_overlay, without its quotes
		std::string overlayValue(const std::string& line)
		{
			const size_t equals = line.find('=');
			if (equals == std::string::npos || util::trim(line.substr(0, equals)) != "overlay0_overlay")
				return "";

			std::string value = util::trim(line.substr(equals + 1));
			if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
				value = value.substr(1, value.size() - 2);
			return value;
		}

		std::optional<fs::path> imageFromConfig(const fs::path& config)
		{
			std::ifstream file(config);
			std::string line;
			while (std::getline(file, line))
			{
				const std::string value = overlayValue(line);
				std::error_code ec;
				if (!value.empty() && fs::exists(config.parent_path() / value, ec))
					return config.parent_path() / value;
			}
			return std::nullopt;
		}
	}   // namespace

	std::optional<fs::path> childNoCase(const fs::path& dir, const std::string& name)
	{
		std::error_code ec;
		if (fs::exists(dir / name, ec))
			return dir / name;

		const std::string wanted = util::lower(name);
		for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
		{
			if (util::lower(it->path().filename().string()) == wanted)
				return it->path();
		}
		return std::nullopt;
	}

	std::optional<fs::path> overlayIn(const fs::path& dir, const std::string& name, Kind kind)
	{
		if (kind == Kind::Image)
		{
			if (auto png = childNoCase(dir, name + ".png"))
				return png;
			if (auto config = childNoCase(dir, name + ".cfg"))
				return imageFromConfig(*config);
			return std::nullopt;
		}

		for (const char* extension : { ".cfg", ".png" })
		{
			if (auto file = childNoCase(dir, name + extension))
				return file;
		}
		return std::nullopt;
	}
}   // namespace es::launcher::reference::decorations::files
