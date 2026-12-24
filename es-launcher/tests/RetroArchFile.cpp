// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "RetroArchFile.h"

#include "Helpers.h"

#include <fstream>

namespace tests
{
	ConfigFile ConfigFile::load(const fs::path& file)
	{
		ConfigFile config;
		std::ifstream in(file);
		for (std::string line; std::getline(in, line);)
			if (const size_t equal = line.find(" = \""); equal != std::string::npos)
				config.mValues[line.substr(0, equal)] = line.substr(equal + 4, line.size() - equal - 5);
		return config;
	}

	void ConfigFile::save(const fs::path& file) const
	{
		std::string text;
		for (const auto& [key, value] : mValues)
			text += key + " = \"" + value + "\"\n";
		writeFile(file, text);
	}

	std::optional<std::string> ConfigFile::get(const std::string& key) const
	{
		const auto it = mValues.find(key);
		return it == mValues.end() ? std::nullopt : std::optional(it->second);
	}

	void ConfigFile::set(const std::string& key, const std::string& value)
	{
		mValues[key] = value;
	}

	void ConfigFile::add(const ConfigFile& other)
	{
		for (const auto& [key, value] : other.mValues)
			mValues[key] = value;
	}
}   // namespace tests
