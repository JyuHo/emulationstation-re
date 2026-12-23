// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "RetroArchRun.h"

#include "Helpers.h"
#include "es-launcher/Launcher.h"

#include <algorithm>
#include <utility>

namespace tests
{
	RetroArchRun runRetroArch(LaunchContext ctx, const ConfigFile& before)
	{
		const TempDir tmp;
		const auto usePath = [&tmp](fs::path& path, const char* name)
		{
			if (path.empty())
				path = tmp.path / name;
		};
		usePath(ctx.paths.bios, "bios");
		usePath(ctx.paths.saves, "saves");
		usePath(ctx.paths.screenshots, "shots");
		usePath(ctx.paths.cache, "cache");
		usePath(ctx.paths.emulatorConfigs, "emulators");
		if (ctx.core.empty())
			ctx.core = "unknown";
		std::string library = ctx.core;
		std::ranges::replace(library, '-', '_');
		ctx.paths.cores = tmp.path / "cores";
		writeFile(ctx.paths.cores / (library + "_libretro.so"), "");
		writeFile(tmp.path / "retroarch", "#!/bin/sh\n", true);
		ctx.emulator = "libretro";
		ctx.installedEmulators["retroarch"] = { (tmp.path / "retroarch").string() };

		const fs::path folder = ctx.paths.emulatorConfigs / "retroarch";
		before.save(folder / "retroarch.cfg");
		fs::remove(folder / "retroarch-core-options.cfg");
		const Command command = Launch(ctx).prepare();
		RetroArchRun run{ ConfigFile::load(folder / "retroarch.cfg"), ConfigFile::load(folder / "retroarch-core-options.cfg"), {}, readFile(folder / "decoration.cfg") };
		run.arguments.assign(command.argv.begin() + 5, command.argv.end());   // retroarch -L <core> --config <file>
		return run;
	}

	void configure(const LaunchContext& ctx, ConfigFile& config)
	{
		config = runRetroArch(ctx, config).config;
	}

	std::optional<fs::path> shaderOf(const LaunchContext& ctx)
	{
		const std::vector<std::string> arguments = runRetroArch(ctx).arguments;
		const auto it = std::ranges::find(arguments, "--set-shader");
		return it == arguments.end() ? std::nullopt : std::optional<fs::path>(*(it + 1));
	}

	std::optional<fs::path> decorationOf(const LaunchContext& ctx)
	{
		const RetroArchRun run = runRetroArch(ctx);
		if (run.config.get("input_overlay_enable") != "true")
			return std::nullopt;
		const fs::path file = run.config.get("input_overlay").value_or("");
		if (file.filename() != "decoration.cfg")
			return file;
		const size_t start = run.decoration.find("overlay0_overlay = \"") + 20;
		return run.decoration.substr(start, run.decoration.find('"', start) - start);
	}

	Core::Core(std::string name)
	    : mName(std::move(name))
	{
	}

	RetroArchRun Core::run(LaunchContext ctx) const
	{
		ctx.core = mName;
		return runRetroArch(ctx);
	}

	void Core::addOptions(const LaunchContext& ctx, ConfigFile& options) const
	{
		options.add(run(ctx).options);
	}

	void Core::addConfig(const LaunchContext& ctx, ConfigFile& config) const
	{
		config.add(run(ctx).config);
	}

	fs::path Core::game(const LaunchContext& ctx) const
	{
		// the last argument: all the other ones are pairs
		const std::vector<std::string> arguments = run(ctx).arguments;
		return arguments.size() % 2 == 1 ? fs::path(arguments.back()) : fs::path();
	}

	std::optional<std::string> Core::device(const LaunchContext& ctx, int player) const
	{
		return run(ctx).config.get("input_libretro_device_p" + std::to_string(player));
	}

	std::optional<std::string> Core::stick(const LaunchContext& ctx) const
	{
		return run(ctx).config.get("input_player1_analog_dpad_mode");
	}
}   // namespace tests
