// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

#include "duckstation/DuckStationGenerator.h"

#include "duckstation/DuckStationBios.h"
#include "duckstation/DuckStationVideo.h"
#include "es-launcher/LaunchError.h"
#include "util/EmulatorCommand.h"
#include "util/Files.h"
#include "util/Gamepad.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <exception>
#include <fstream>

namespace es::launcher::duckstation
{
	namespace fs = std::filesystem;
	using util::IniFile;

	ES_LAUNCHER_REGISTER_GENERATOR("duckstation", DuckStationGenerator)

	namespace
	{
		constexpr std::pair<const char*, const char*> languages[] = {
			{ "en_US", "en" },
			{ "de_DE", "de" },
			{ "fr_FR", "fr" },
			{ "es_ES", "es" },
			{ "he_IL", "he" },
			{ "it_IT", "it" },
			{ "ja_JP", "ja" },
			{ "nl_NL", "nl" },
			{ "pl_PL", "pl" },
			{ "pt_BR", "pt-br" },
			{ "pt_PT", "pt-pt" },
			{ "ru_RU", "ru" },
			{ "zh_CN", "zh-cn" },
		};

		std::string language()
		{
			const char* lang = std::getenv("LANG");
			std::string_view prefix = lang != nullptr ? std::string_view(lang).substr(0, 5) : std::string_view();
			for (const auto& [locale, code] : languages)
				if (prefix == locale)
					return code;
			return "en";
		}

		const char* boolString(bool value)
		{
			return value ? "true" : "false";
		}

		// DuckStation resolves relative paths in an .m3u against its own folder: rewrite it with
		// absolute paths, next to its other runtime files
		fs::path absoluteM3u(const fs::path& m3u, const fs::path& dir)
		{
			std::ifstream in(m3u);
			std::vector<fs::path> discs;
			std::string line;
			while (std::getline(in, line))
			{
				while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
					line.pop_back();
				if (line.empty() || line.front() == '#')
					continue;

				fs::path disc(line);
				std::error_code ec;
				if (!(disc.is_absolute() && fs::exists(disc, ec)))
					disc = m3u.parent_path() / fs::path(line).relative_path();
				discs.push_back(disc);
			}

			if (discs.empty())
				return m3u;

			std::string content;
			for (const auto& disc : discs)
				content += disc.string() + "\n";

			fs::path rewritten = dir / m3u.filename();
			util::writeFileAtomically(rewritten, content);
			return rewritten;
		}
	}   // namespace

	fs::path DuckStationGenerator::dataDirectory(const LaunchContext& ctx)
	{
		return ctx.paths.configFor("duckstation") / "duckstation";
	}

	void DuckStationGenerator::writeSettings(const LaunchContext& ctx, IniFile& ini)
	{
		const Settings& s = ctx.settings;

		// [Main]
		ini.set("Main", "SettingsVersion", "3");
		ini.set("Main", "InhibitScreensaver", "true");
		ini.set("Main", "StartPaused", "false");
		ini.set("Main", "StartFullscreen", "true");
		ini.set("Main", "PauseOnFocusLoss", "false");
		ini.set("Main", "PauseOnMenu", "true");
		ini.set("Main", "ConfirmPowerOff", "false");
		ini.set("Main", "ApplyGameSettings", "true");
		ini.set("Main", "SetupWizardIncomplete", "false");
		ini.set("Main", "EnableDiscordPresence", "false");
		ini.set("Main", "AutoEnableAnalog", "true");
		// The AppImage asks, in a modal dialog over the game, to create a desktop shortcut on its
		// first start and to install each new release; ES installs and updates the emulators.
		ini.set("Main", "NoDesktopFile", "true");
		ini.set("AutoUpdater", "CheckAtStartup", "false");
		ini.set("Main", "EmulationSpeed", s.getString("duckstation_clocking", "1"));
		ini.set("Main", "SyncToHostRefreshRate", s.getString("duckstation_hrr", "false"));
		ini.set("Main", "Language", language());

		// rewind: the length the player chose, in seconds
		ini.set("Main", "RewindEnable", "true");
		ini.set("Main", "RewindFrequency", "1");
		std::string rewind = s.getString("duckstation_rewind");
		if (rewind == "120" || rewind == "90" || rewind == "60" || rewind == "30" || rewind == "15")
			ini.set("Main", "RewindSaveSlots", rewind);
		else if (rewind == "10")
		{
			ini.set("Main", "RewindSaveSlots", "100");
			ini.set("Main", "RewindFrequency", "0.100000");
		}
		else if (rewind == "5")
		{
			ini.set("Main", "RewindSaveSlots", "50");
			ini.set("Main", "RewindFrequency", "0.050000");
		}
		else
			ini.set("Main", "RewindEnable", "false");

		// [Console]
		ini.set("Console", "Region", s.getString("duckstation_region", "Auto"));
		ini.set("Console", "EnableCheats", s.getString("duckstation_cheats", "false"));

		writeBios(ctx, ini);

		// [CPU]
		ini.set("CPU", "ExecutionMode", s.getString("duckstation_executionmode", "Recompiler"));
		if (s.isSet("duckstation_overclock"))
		{
			int overclock = 100;
			try
			{
				overclock = std::clamp(std::stoi(s.getString("duckstation_overclock")), 1, 1000);
			}
			catch (const std::exception&)
			{
				overclock = 100;
			}
			ini.set("CPU", "OverclockEnable", boolString(overclock != 100));
			ini.set("CPU", "OverclockNumerator", std::to_string(overclock));
			ini.set("CPU", "OverclockDenominator", "100");
		}

		writeVideo(ctx, ini);

		// [GameList]
		ini.set("GameList", "RecursivePaths", ctx.game.rom.parent_path().string());

		// [Cheevos]
		if (s.getBool("retroachievements", false))
		{
			ini.set("Cheevos", "Enabled", "true");
			ini.set("Cheevos", "Username", s.getString("retroachievements.username"));
			ini.set("Cheevos", "Token", s.getString("retroachievements.token"));
			ini.set("Cheevos", "ChallengeMode", boolString(s.getBool("retroachievements.hardcore", false)));
			ini.set("Cheevos", "Overlays", boolString(s.getBool("retroachievements.challenge_indicators", false)));
			ini.set("Cheevos", "LeaderboardNotifications", boolString(s.getBool("retroachievements.leaderboards", false)));
			ini.set("Cheevos", "EncoreMode", boolString(s.getBool("retroachievements.encore", false)));
			ini.set("Cheevos", "UnofficialTestMode", boolString(s.getBool("retroachievements.unofficial", false)));
		}
		else
			ini.set("Cheevos", "Enabled", "false");

		// [TextureReplacements]: in <data>/textures/<game id>
		std::string textures = s.getString("duckstation_custom_textures");
		ini.set("TextureReplacements", "EnableVRAMWriteReplacements", boolString(textures != "false" && textures != "0"));
		ini.set("TextureReplacements", "PreloadTextures", boolString(textures == "preload"));

		// [InputSources]
		ini.set("InputSources", "SDL", "true");
		ini.set("InputSources", "SDLControllerEnhancedMode", "false");
		ini.set("InputSources", "Evdev", "false");
		ini.set("InputSources", "XInput", "false");
		ini.set("InputSources", "RawInput", "false");

		// [MemoryCards] and [Folders]: absolute, so they do not depend on where the data folder is
		fs::path saves = ctx.paths.saves / "psx";
		ini.set("MemoryCards", "Directory", saves.string());
		ini.set("Folders", "SaveStates", (saves / "duckstation").string());
		ini.set("Folders", "Screenshots", ctx.paths.screenshots.string());
		ini.set("Folders", "Cache", (ctx.paths.cache / "duckstation").string());

		// [CDROM]
		ini.set("CDROM", "AllowBootingWithoutSBIFile", s.getString("duckstation_boot_without_sbi", "false"));

		// [UI]
		ini.set("UI", "UnofficialBuildWarningConfirmed", "true");

		writeControllers(ctx, ini);
	}

	Command DuckStationGenerator::configure(const LaunchContext& ctx)
	{
		fs::path home = ctx.paths.configFor("duckstation");
		fs::path saves = ctx.paths.saves / "psx";

		auto program = util::emulatorCommand(ctx, "duckstation", { "duckstation-qt", "duckstation" }, { home, saves, ctx.paths.bios, ctx.paths.screenshots, ctx.paths.cache, ctx.game.rom.parent_path() });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "DuckStation is not installed: install it from the emulator catalog or with your package manager.");

		fs::path settingsPath = dataDirectory(ctx) / "settings.ini";
		IniFile settings = IniFile::load(settingsPath);
		writeSettings(ctx, settings);

		fs::path rom = ctx.game.rom;
		try
		{
			for (const fs::path& dir : { saves, saves / "duckstation", ctx.paths.screenshots, ctx.paths.cache / "duckstation" })
				fs::create_directories(dir);

			settings.save(settingsPath);

			if (rom.extension() == ".m3u")
				rom = absoluteM3u(rom, home / "m3u");
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the DuckStation configuration: ") + e.what());
		}

		Command cmd;
		cmd.bezelOverlay = bezelOverlay(ctx);
		cmd.argv = *program;
		cmd.argv.insert(cmd.argv.end(), { "-batch", "-nogui", "-fullscreen" });
		if (!ctx.saveState.file.empty())
			cmd.argv.insert(cmd.argv.end(), { "-statefile", ctx.saveState.file.string() });
		cmd.argv.insert(cmd.argv.end(), { "--", rom.string() });

		cmd.env["XDG_CONFIG_HOME"] = home.string();
		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}   // namespace es::launcher::duckstation
