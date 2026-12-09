// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.dosbox_staging), Copyright (c) 2026 The Batocera Team.

#include "dosbox/DosboxStagingGenerator.h"

#include "es-launcher/LaunchError.h"
#include "util/EmulatorCommand.h"
#include "util/Gamepad.h"
#include "util/Text.h"

#include <filesystem>
#include <optional>
#include <system_error>

namespace es::launcher::dosbox
{
	namespace fs = std::filesystem;

	ES_LAUNCHER_REGISTER_GENERATOR("dosbox_staging", DosboxStagingGenerator)

	namespace
	{
		using util::lower;

		// the file of directory named name, whatever its case (DOS games: DOSBOX.BAT)
		std::optional<fs::path> findFile(const fs::path& directory, const std::string& name)
		{
			std::error_code ec;
			for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
			{
				if (it->is_regular_file(ec) && lower(it->path().filename().string()) == name)
					return it->path();
			}
			return std::nullopt;
		}

		fs::path gameDir(const LaunchContext& ctx)
		{
			std::error_code ec;
			return fs::is_directory(ctx.game.rom, ec) ? ctx.game.rom : ctx.game.rom.parent_path();
		}
	}

	std::vector<std::string> DosboxStagingGenerator::arguments(const LaunchContext& ctx)
	{
		fs::path game = gameDir(ctx);
		fs::path resources = ctx.paths.configFor("dosbox");

		// Each -c runs a DOS command at startup. The "set" ones leave variables for the game's own
		// scripts: %WORKDIR%, %RESDIR% and %RESCONF% for the shared resources, %GAMECFG%,
		// %GAMECONF% and %GAMEBAT% for the files found in the game's folder.
		std::vector<std::string> args = { "--fullscreen", "--working-dir", game.string(), "-c", "set WORKDIR=" + game.string() };

		std::error_code ec;
		if (fs::is_directory(resources, ec))
		{
			args.insert(args.end(), { "-c", "set RESDIR=" + resources.string() });
			if (auto conf = findFile(resources, "dosbox-staging.conf"))
				args.insert(args.end(), { "-c", "set RESCONF=" + conf->string() });
		}

		// the game's own files: a dosbox.cfg is preferred to a dosbox.conf; dosbox.bat is started
		const auto cfg = findFile(game, "dosbox.cfg");
		const auto conf = cfg ? std::nullopt : findFile(game, "dosbox.conf");
		const auto bat = findFile(game, "dosbox.bat");
		if (cfg || conf)
		{
			const std::string name = (cfg ? *cfg : *conf).filename().string();
			args.insert(args.end(), { "--conf", name, "-c", (cfg ? "set GAMECFG=" : "set GAMECONF=") + name });
		}
		if (bat)
		{
			const std::string name = bat->filename().string();
			args.insert(args.end(), { name, "-c", "set GAMEBAT=" + name });
		}

		if (cfg || conf || bat)
			// a configured game: no startup logos, and DOSBox quits with the game
			args.insert(args.end(), { "--set", "startup_verbosity=quiet", "--exit" });
		else
			// otherwise a C:\> prompt in the game's folder
			args.insert(args.end(), { "-c", "@echo off", "-c", "mount c .", "-c", "c:" });
		return args;
	}

	Command DosboxStagingGenerator::configure(const LaunchContext& ctx)
	{
		auto program = util::emulatorCommand(ctx, "dosbox_staging", { "dosbox-staging", "dosbox" }, {
			ctx.paths.configFor("dosbox"), gameDir(ctx) });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "DOSBox Staging is not installed: install it with your package manager (dosbox-staging).");

		Command cmd;
		cmd.argv = *program;
		std::vector<std::string> args = arguments(ctx);
		cmd.argv.insert(cmd.argv.end(), args.begin(), args.end());
		cmd.workingDirectory = gameDir(ctx);

		cmd.closeOnHotkey = true;   // it quits on Ctrl+F9
		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}
