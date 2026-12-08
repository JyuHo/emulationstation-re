// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

#include "duckstation/DuckStationBios.h"

#include "duckstation/DuckStationGenerator.h"
#include "es-launcher/LaunchError.h"
#include "util/IniFile.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <map>
#include <string>
#include <utility>

namespace es::launcher::duckstation
{
	namespace fs = std::filesystem;
	using util::IniFile;

	namespace
	{
		// The BIOS files DuckStation accepts, by region, in the order they are preferred.
		// The universal image boots any region, so it is tried before the regional ones.
		constexpr std::pair<const char*, std::array<const char*, 8>> biosLists[] = {
			{ "NTSCU", { "scph101.bin", "scph1001.bin", "scph5501.bin", "scph7001.bin", "scph7501.bin" } },
			{ "PAL", { "scph1002.bin", "scph5502.bin", "scph5552.bin", "scph7002.bin", "scph7502.bin", "scph9002.bin", "scph102a.bin", "scph102b.bin" } },
			{ "NTSCJ", { "scph100.bin", "scph1000.bin", "scph3000.bin", "scph3500.bin", "scph5500.bin", "scph7000.bin", "scph7003.bin" } },
			{ "Uni", { "psxonpsp660.bin", "ps1_rom.bin" } },
		};

		constexpr std::pair<const char*, const char*> biosKeys[] = {
			{ "NTSCU", "PathNTSCU" },
			{ "PAL", "PathPAL" },
			{ "NTSCJ", "PathNTSCJ" },
		};

		std::string lower(std::string s)
		{
			std::ranges::transform(s, s.begin(), [](unsigned char c)
			    { return static_cast<char>(std::tolower(c)); });
			return s;
		}
	}   // namespace

	std::map<std::string, std::string> DuckStationGenerator::findBios(const fs::path& dir)
	{
		std::map<std::string, std::string> lowerNames;   // lower case -> as on disk
		std::error_code ec;
		for (const auto& entry : fs::directory_iterator(dir, ec))
			if (entry.is_regular_file(ec))
				lowerNames.emplace(lower(entry.path().filename().string()), entry.path().filename().string());

		std::map<std::string, std::string> found;
		for (const auto& [region, files] : biosLists)
		{
			for (const char* file : files)
			{
				if (file == nullptr)
					break;
				auto it = lowerNames.find(file);
				if (it != lowerNames.end())
				{
					found.emplace(region, it->second);
					break;
				}
			}
		}
		return found;
	}

	void writeBios(const LaunchContext& ctx, IniFile& ini)
	{
		// Look at the root of the BIOS folder first, as most BIOS packs and batocera do,
		// then in psx/. The directory that matched is the one DuckStation searches.
		fs::path biosDir = ctx.paths.bios;
		auto bios = DuckStationGenerator::findBios(biosDir);
		if (bios.empty())
		{
			biosDir = ctx.paths.bios / "psx";
			bios = DuckStationGenerator::findBios(biosDir);
		}
		if (bios.empty())
			throw LaunchError(ErrorCode::Generic, "No PlayStation BIOS found in " + ctx.paths.bios.string() + " (scph1001.bin, scph5501.bin...).");

		ini.set("BIOS", "SearchDirectory", biosDir.string());
		ini.set("BIOS", "PatchFastBoot", ctx.settings.getString("duckstation_PatchFastBoot", "false"));
		if (ctx.settings.isSet("duckstation_cd_speed"))
		{
			ini.set("CDROM", "ReadSpeedup", ctx.settings.getString("duckstation_cd_speed", "1"));
			ini.set("CDROM", "SeekSpeedup", ctx.settings.getString("duckstation_cd_speed", "1"));
		}

		// One image boots every region; otherwise each region gets its own path, and a
		// region without a file loses its key so that a stale path cannot survive.
		auto universal = bios.find("Uni");
		for (const auto& [region, key] : biosKeys)
		{
			if (universal != bios.end())
				ini.set("BIOS", key, universal->second);
			else if (auto it = bios.find(region); it != bios.end())
				ini.set("BIOS", key, it->second);
			else
				ini.remove("BIOS", key);
		}
	}
}   // namespace es::launcher::duckstation
