// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// The C++ code that es-launch/src/dolphin_profiles.rs replaced.
#include "reference/DolphinProfiles.h"

#include "util/IniFile.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace es::launcher::reference
{
	namespace fs = std::filesystem;
	using util::IniFile;

	namespace
	{
		// Dolphin profiles store "Device = evdev/<n>/<name>" (Batocera) or the SDL equivalent.
		struct ProfileDevice
		{
			std::string prefix;
			int index = 0;
			std::string name;
		};

		bool parseProfileDevice(std::string_view value, ProfileDevice& result)
		{
			const size_t first = value.find('/');
			const size_t second = first == std::string_view::npos ? std::string_view::npos : value.find('/', first + 1);
			if (first == std::string_view::npos || second == std::string_view::npos)
				return false;

			const std::string_view index = value.substr(first + 1, second - first - 1);
			if (index.empty() || !std::all_of(index.cbegin(), index.cend(), [](unsigned char c)
			                         { return std::isdigit(c) != 0; }))
				return false;

			result.prefix = value.substr(0, first);
			result.index = std::stoi(std::string(index));
			result.name = value.substr(second + 1);
			return !result.name.empty();
		}

		int sdlOrdinal(const std::string& device)
		{
			ProfileDevice parsed;
			return parseProfileDevice(device, parsed) && parsed.prefix == "SDL" ? parsed.index : 0;
		}

		std::string profilePadName(const std::string& name)
		{
			std::string result = name;
			std::ranges::replace(result, ',', '.');
			return result;
		}

		void replaceAll(std::string& text, const std::string& from, const std::string& to)
		{
			if (from.empty())
				return;

			for (size_t pos = 0; (pos = text.find(from, pos)) != std::string::npos; pos += to.size())
				text.replace(pos, from.size(), to);
		}

		void writePadProfile(IniFile& ini, const std::string& section, const fs::path& file,
		    const ProfileDevice& profile, const std::string& device)
		{
			IniFile source = IniFile::load(file);
			const std::string refs[] = {
				profile.prefix + "/" + std::to_string(profile.index) + "/" + profile.name,
				"evdev/" + std::to_string(profile.index) + "/" + profile.name,
				"SDL/" + std::to_string(profile.index) + "/" + profile.name,
			};

			for (auto& [key, value] : source.entries("Profile"))
			{
				if (key == "Device")
					continue;

				for (const std::string& ref : refs)
					replaceAll(value, ref, device);
				ini.set(section, key, value);
			}

			ini.set(section, "Device", device);
		}
	}   // namespace

	bool applyPadProfile(IniFile& ini, const std::string& section, const std::string& padName,
	    const fs::path& directory, const std::string& device)
	{
		std::error_code ec;
		if (!fs::is_directory(directory, ec))
			return false;

		std::vector<fs::path> files;
		for (const auto& entry : fs::directory_iterator(directory, ec))
		{
			if (ec)
				break;
			if (entry.is_regular_file(ec) && entry.path().extension() == ".ini")
				files.push_back(entry.path());
		}
		std::ranges::sort(files);

		const std::string wanted = profilePadName(padName);
		const int sameIndex = sdlOrdinal(device);
		ProfileDevice shared;
		fs::path sharedFile;
		bool hasShared = false;

		for (const fs::path& file : files)
		{
			IniFile source = IniFile::load(file);
			auto value = source.get("Profile", "Device");
			if (!value)
				continue;

			ProfileDevice profile;
			if (!parseProfileDevice(*value, profile) || profilePadName(profile.name) != wanted)
				continue;

			if (profile.index == sameIndex)
			{
				writePadProfile(ini, section, file, profile, device);
				return true;
			}

			if (!hasShared)
			{
				shared = profile;
				sharedFile = file;
				hasShared = true;
			}
		}

		if (hasShared)
		{
			// Another pad of the same name: point the saved references at this one.
			writePadProfile(ini, section, sharedFile, shared, device);
			return true;
		}

		return false;
	}
}   // namespace es::launcher::reference
