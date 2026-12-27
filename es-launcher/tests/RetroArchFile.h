// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace tests
{
	// A file of RetroArch: lines of `key = "value"`
	class ConfigFile
	{
	  public:
		static ConfigFile load(const std::filesystem::path& file);
		void save(const std::filesystem::path& file) const;

		std::optional<std::string> get(const std::string& key) const;
		void set(const std::string& key, const std::string& value);
		void add(const ConfigFile& other);   // the values of another file

	  private:
		std::map<std::string, std::string> mValues;
	};
}   // namespace tests
