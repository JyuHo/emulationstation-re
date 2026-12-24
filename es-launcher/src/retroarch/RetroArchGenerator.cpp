// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

#include "retroarch/RetroArchGenerator.h"

#include "es-launcher/EvdevLayout.h"
#include "es-launcher/FindCore.h"
#include "es-launcher/LaunchError.h"
#include "retroarch/Cores.h"
#include "retroarch/RetroArchChallenge.h"
#include "retroarch/RetroArchNetplay.h"
#include "util/EmulatorCommand.h"
#include "util/Files.h"

#include <cstdlib>

namespace es::launcher::retroarch
{
	namespace fs = std::filesystem;

	ES_LAUNCHER_REGISTER_GENERATOR("libretro", RetroArchGenerator)

	// The places a core may be installed, in priority order: the folders in
	// ES_LIBRETRO_CORES_DIR, the catalog's own cores, the user's RetroArch folder and the
	// distribution paths. RetroArch loads the first file whose name matches, so the
	// launcher resolves the same list before starting it.
	std::vector<fs::path> RetroArchGenerator::coreDirectories(const fs::path& catalogCores)
	{
		std::vector<fs::path> dirs = util::pathsFromEnv("ES_LIBRETRO_CORES_DIR");

		if (!catalogCores.empty())
			dirs.push_back(catalogCores);

		fs::path configHome;
		if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg != nullptr && xdg[0] == '/')
			configHome = xdg;
		else if (const char* home = std::getenv("HOME"); home != nullptr)
			configHome = fs::path(home) / ".config";

		if (!configHome.empty())
			dirs.push_back(configHome / "retroarch" / "cores");

		for (const char* dir : { "/usr/lib/libretro", "/usr/lib64/libretro", "/usr/local/lib/libretro",
		         "/usr/lib/x86_64-linux-gnu/libretro", "/usr/lib/aarch64-linux-gnu/libretro" })
			dirs.emplace_back(dir);

		return dirs;
	}

	// Point every RetroArch directory at the ES layout and turn off its own save sorting:
	// saves must land in saves/<system>/ and not in a folder named after the core, or ES
	// would not find them for the next game. Missing directories are created here so
	// that RetroArch does not fail on its first start.
	void RetroArchGenerator::setPaths(const LaunchContext& ctx, ConfigFile& config, const fs::path& coresDir)
	{
		fs::path configDir = ctx.paths.configFor("retroarch");
		fs::path saves = ctx.paths.saves / ctx.game.system;
		fs::path cache = ctx.paths.cache / "retroarch";

		for (const fs::path& dir : { saves, ctx.paths.screenshots, cache })
		{
			std::error_code ec;
			if (!dir.empty())
				fs::create_directories(dir, ec);
		}

		config.set("core_options_path", (configDir / "retroarch-core-options.cfg").string());
		config.set("system_directory", ctx.paths.bios.string());
		config.set("savefile_directory", saves.string());
		config.set("savestate_directory", saves.string());
		config.set("screenshot_directory", ctx.paths.screenshots.string());
		config.set("cache_directory", cache.string());
		config.set("libretro_directory", coresDir.string());

		// The .info files of the emulator catalog cover all the cores it installs
		std::error_code ec;
		if (!ctx.paths.cores.empty() && fs::is_directory(ctx.paths.cores / "info", ec))
			config.set("libretro_info_path", (ctx.paths.cores / "info").string());
		else if (fs::is_directory("/usr/share/libretro/info", ec))
			config.set("libretro_info_path", "/usr/share/libretro/info");

		// saves land in saves/<system>/, never in a sub folder named after the core
		config.set("sort_savefiles_enable", false);
		config.set("sort_savestates_enable", false);
		config.set("sort_savefiles_by_content_enable", false);
		config.set("sort_savestates_by_content_enable", false);
	}

	// Write retroarch.cfg and the core options, then build the command line. The config
	// is written from scratch on each launch: every setter below owns its keys, while
	// keys the launcher does not know stay as the player left them. The core profile
	// adds the options and arguments that are specific to the selected libretro core.
	Command RetroArchGenerator::configure(const LaunchContext& ctx)
	{
		if (ctx.core.empty())
			throw LaunchError(ErrorCode::InvalidConfiguration, "No libretro core is selected for this game.");

		auto core = findCore(ctx.core, ctx.paths);
		if (!core)
			throw LaunchError(ErrorCode::CoreMissing, "The libretro core \"" + ctx.core + "\" is not installed (" + coreLibraryName(ctx.core) + ").");

		// The catalog installs RetroArch under the id "retroarch", whatever ctx.emulator says
		// ("libretro" in es_systems.cfg). A Flatpak RetroArch needs to reach everything below.
		std::vector<fs::path> shared = {
			ctx.paths.configFor("retroarch"), ctx.paths.saves, ctx.paths.bios, ctx.paths.screenshots,
			ctx.paths.cache, core->parent_path(), ctx.game.rom.parent_path()
		};
		shared.insert(shared.end(), ctx.paths.videoFilters.begin(), ctx.paths.videoFilters.end());
		shared.insert(shared.end(), ctx.paths.shaders.begin(), ctx.paths.shaders.end());
		shared.insert(shared.end(), ctx.paths.decorations.begin(), ctx.paths.decorations.end());

		auto retroarch = util::emulatorCommand(ctx, "retroarch", "retroarch", shared);
		if (!retroarch)
			throw LaunchError(ErrorCode::EmulatorMissing, "RetroArch is not installed: install it from the emulator catalog or with your package manager.");

		const Core& profile = coreProfile(ctx.core);
		fs::path configDir = ctx.paths.configFor("retroarch");
		fs::path configPath = configDir / "retroarch.cfg";
		fs::path optionsPath = configDir / "retroarch-core-options.cfg";

		// retroarch.cfg
		ConfigFile config = ConfigFile::load(configPath);
		setPaths(ctx, config, core->parent_path());
		setVideoAndAudio(ctx, config);
		setDecoration(ctx, config);
		setControllers(ctx, config);
		setSaveStates(ctx, config);
		setAchievements(ctx, config);
		setTranslation(ctx, config);
		setNetplay(ctx, config);
		profile.setConfig(ctx, config);

		for (const auto& [key, value] : ctx.settings.withPrefix("retroarch."))
			config.set(key, value);

		// core options
		ConfigFile options = ConfigFile::load(optionsPath);
		profile.setCoreOptions(ctx, options);

		for (const auto& [key, value] : ctx.settings.withPrefix("retroarchcore."))
			options.set(key, value);

		try
		{
			config.save(configPath);
			options.save(optionsPath);
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the RetroArch configuration: ") + e.what());
		}

		Command cmd;
		cmd.argv = *retroarch;
		cmd.argv.insert(cmd.argv.end(), { "-L", core->string(), "--config", configPath.string() });

		// The player's own per-system and per-game overrides, appended with --appendconfig:
		// RetroArch applies them after the main config, and a missing file is simply
		// skipped. Both overrides live in the launcher's config folder, next to the main
		// one, so that the emulator menus edit the same files.
		std::string append;
		for (const fs::path& extra : { configDir / (ctx.game.system + ".cfg"), configDir / ctx.game.system / (util::fileName(ctx.game.rom) + ".cfg") })
		{
			std::error_code ec;
			if (fs::is_regular_file(extra, ec))
				append += (append.empty() ? "" : "|") + extra.string();
		}
		// Last, so that nothing changes it
		if (ctx.challenge)
			append += (append.empty() ? "" : "|") + writeChallengeConfig(ctx, *ctx.challenge).string();
		if (!append.empty())
			cmd.argv.insert(cmd.argv.end(), { "--appendconfig", append });

		if (auto shader = shaderPreset(ctx))
			cmd.argv.insert(cmd.argv.end(), { "--set-shader", shader->string() });

		appendNetplayCommand(ctx, cmd);

		// load a save state chosen in ES (the autosave is loaded through savestate_auto_load)
		if (ctx.saveState.slot && !ctx.saveState.file.empty() && !ctx.saveState.autoSave)
			cmd.argv.insert(cmd.argv.end(), { "-e", std::to_string(*ctx.saveState.slot) });

		for (std::string& arg : coreProfile(ctx.core).commandArguments(ctx))
			cmd.argv.push_back(std::move(arg));
		// a core may take no content: it finds the game itself
		if (std::filesystem::path rom = coreProfile(ctx.core).romArgument(ctx); !rom.empty())
			cmd.argv.push_back(rom.string());
		return cmd;
	}
}   // namespace es::launcher::retroarch

// the emulator is called "libretro" in es_systems.cfg; "retroarch" is accepted too
namespace
{
	using es::launcher::retroarch::RetroArchGenerator;
	const bool registeredRetroArchAlias = es::launcher::Registry::instance().add(
	    "retroarch", []
	    { return std::unique_ptr<es::launcher::Generator>(new RetroArchGenerator()); });
}   // namespace

std::optional<std::filesystem::path> es::launcher::findCore(const std::string& core, const LaunchPaths& paths)
{
	return util::findFile(retroarch::coreLibraryName(core), retroarch::RetroArchGenerator::coreDirectories(paths.cores));
}
