// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.shadps4), Copyright (c) 2026 The Batocera Team.

#include "shadps4/ShadPS4Generator.h"

#include "es-launcher/LaunchError.h"
#include "util/EmulatorCommand.h"
#include "util/Files.h"
#include "util/Gamepad.h"
#include "util/Text.h"
#include "utils/JsonDocument.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>

namespace es::launcher::shadps4
{
	namespace fs = std::filesystem;

	ES_LAUNCHER_REGISTER_GENERATOR("shadps4", ShadPS4Generator)

	namespace
	{
		using util::lower;
	}

	fs::path ShadPS4Generator::gameFile(const fs::path& rom)
	{
		std::error_code ec;
		if (lower(rom.extension().string()) == ".zar")
			return rom;
		if (fs::is_directory(rom, ec))
			return rom / "eboot.bin";
		return rom.parent_path() / "eboot.bin";
	}

	std::string ShadPS4Generator::writeSettings(const LaunchContext& ctx, const std::string& text)
	{
		const Settings& s = ctx.settings;
		// the folder of the games: the one of the .zar, else the one of the game folder
		fs::path game = gameFile(ctx.game.rom);
		fs::path roms = game == ctx.game.rom ? game.parent_path() : game.parent_path().parent_path();

		Utils::Json::Document doc;
		if (doc.parse(text) && !doc.root().isObject())
			doc = {};

		const Utils::Json::Value general = doc.root().getOrAdd("General");
		general.getOrAdd("discord_rpc_enabled").setBoolean(false);
		general.getOrAdd("home_dir").setText((ctx.paths.saves / "ps4").string());
		general.getOrAdd("addon_install_dir").setText((roms / "DLC").string());
		const Utils::Json::Value dirs = general.getOrAdd("install_dirs");
		dirs.setArray();
		const Utils::Json::Value dir = dirs.append();
		dir.getOrAdd("enabled").setBoolean(true);
		dir.getOrAdd("path").setText(roms.string());
		general.getOrAdd("show_fps_counter").setBoolean(s.getBool("shadps4_show_fps", false));
		general.getOrAdd("neo_mode").setBoolean(s.getBool("shadps4_neo_mode", false));
		general.getOrAdd("console_language").setInteger(s.getInt("shadps4_console_lang", 1));

		const Utils::Json::Value gpu = doc.root().getOrAdd("GPU");
		gpu.getOrAdd("full_screen").setBoolean(true);
		gpu.getOrAdd("full_screen_mode").setText("Fullscreen (Borderless)");
		if (ctx.screenWidth > 0 && ctx.screenHeight > 0)
		{
			gpu.getOrAdd("window_width").setInteger(ctx.screenWidth);
			gpu.getOrAdd("window_height").setInteger(ctx.screenHeight);
		}
		gpu.getOrAdd("fsr_enabled").setBoolean(s.getBool("shadps4_fsr", false));
		gpu.getOrAdd("rcas_enabled").setBoolean(s.getBool("shadps4_rcas", true));
		gpu.getOrAdd("hdr_allowed").setBoolean(s.getBool("shadps4_hdr", false));
		std::string present = s.getString("shadps4_present_mode", "Mailbox");
		gpu.getOrAdd("present_mode").setText(present.empty() ? "Mailbox" : present);
		int vblank = s.getInt("shadps4_vblank_freq", 60);
		gpu.getOrAdd("vblank_frequency").setInteger(vblank > 0 ? vblank : 60);
		gpu.getOrAdd("copy_gpu_buffers").setBoolean(s.getBool("shadps4_copy_gpu_buffers", false));
		gpu.getOrAdd("readbacks_mode").setInteger(s.getInt("shadps4_readbacks_mode", 0));
		gpu.getOrAdd("direct_memory_access_enabled").setBoolean(s.getBool("shadps4_dma", false));

		const Utils::Json::Value vulkan = doc.root().getOrAdd("Vulkan");
		vulkan.getOrAdd("pipeline_cache_enabled").setBoolean(true);
		vulkan.getOrAdd("pipeline_cache_archived").setBoolean(s.getBool("shadps4_pipeline_cache", false));

		const Utils::Json::Value log = doc.root().getOrAdd("Log");
		log.getOrAdd("enable").setBoolean(s.getBool("shadps4_logging", true));

		return doc.toString(2) + "\n";
	}

	Command ShadPS4Generator::configure(const LaunchContext& ctx)
	{
		if (ctx.architecture != Architecture::X86_64)
			throw LaunchError(ErrorCode::Generic, "shadPS4 only runs on x86_64 computers.");

		fs::path home = ctx.paths.configFor("shadps4");
		fs::path saves = ctx.paths.saves / "ps4";
		fs::path game = gameFile(ctx.game.rom);
		fs::path roms = game == ctx.game.rom ? game.parent_path() : game.parent_path().parent_path();

		std::error_code ec;
		if (!fs::exists(game, ec))
			throw LaunchError(ErrorCode::Generic, "shadPS4 starts a game from its folder: " + game.string() + " was not found.");

		auto program = util::emulatorCommand(ctx, "shadps4", { "shadps4", "shadPS4" }, { home, saves, roms });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "shadPS4 is not installed: install it from the emulator catalog.");

		fs::path configPath = home / "shadPS4" / "config.json";
		std::ifstream in(configPath);
		std::stringstream text;
		text << in.rdbuf();
		try
		{
			fs::create_directories(saves);
			// shadPS4 hangs when it has no input_config folder
			fs::create_directories(home / "shadPS4" / "input_config");
			util::writeFileAtomically(configPath, writeSettings(ctx, text.str()));
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the shadPS4 configuration: ") + e.what());
		}

		Command cmd;
		cmd.argv = *program;
		cmd.argv.insert(cmd.argv.end(), { "--game", game.string(), "--fullscreen", "true" });
		cmd.env["XDG_DATA_HOME"] = home.string();
		cmd.closeOnHotkey = true;
		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}
