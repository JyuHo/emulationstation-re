// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

// Starts a game with RetroArch, that is not there, to read what the launcher wrote for it.

#pragma once

#include "RetroArchFile.h"
#include "es-launcher/LaunchContext.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace tests
{
	using es::launcher::LaunchContext;

	struct RetroArchRun
	{
		ConfigFile config;
		ConfigFile options;                   // those of the core
		std::vector<std::string> arguments;   // after the configuration
		std::string decoration;               // the file made for a picture alone
	};

	// The game with a configuration that is already there. The paths that the test does not give are temporary.
	RetroArchRun runRetroArch(LaunchContext ctx, const ConfigFile& before = {});

	void configure(const LaunchContext& ctx, ConfigFile& config);   // what a game changes in it
	std::optional<std::filesystem::path> shaderOf(const LaunchContext& ctx);
	std::optional<std::filesystem::path> decorationOf(const LaunchContext& ctx);   // the picture, or the file of RetroArch

	// A core, seen from the files that a game writes
	class Core
	{
	  public:
		explicit Core(std::string name);

		RetroArchRun run(LaunchContext ctx) const;
		void addOptions(const LaunchContext& ctx, ConfigFile& options) const;
		void addConfig(const LaunchContext& ctx, ConfigFile& config) const;
		std::filesystem::path game(const LaunchContext& ctx) const;   // what RetroArch opens
		std::optional<std::string> device(const LaunchContext& ctx, int player) const;
		std::optional<std::string> stick(const LaunchContext& ctx) const;   // "1" when it is also the directional pad

	  private:
		std::string mName;
	};
}   // namespace tests
