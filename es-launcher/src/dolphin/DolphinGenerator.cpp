// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

#include "dolphin/DolphinGenerator.h"

#include "dolphin/DolphinShaders.h"

#include "es-launcher/LaunchError.h"
#include "util/Decorations.h"
#include "util/EmulatorCommand.h"
#include "util/Files.h"
#include "util/Gamepad.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace es::launcher::dolphin
{
	namespace fs = std::filesystem;
	using util::IniFile;

	ES_LAUNCHER_REGISTER_GENERATOR("dolphin", DolphinGenerator)

	namespace
	{
		// Dolphin writes True and False
		const char* boolString(bool value)
		{
			return value ? "True" : "False";
		}

		std::string lower(std::string s)
		{
			std::ranges::transform(s, s.begin(), [](unsigned char c)
			    { return static_cast<char>(std::tolower(c)); });
			return s;
		}

		std::string localeCode()
		{
			const char* lang = std::getenv("LANG");
			return lang != nullptr ? std::string(std::string_view(lang).substr(0, 5)) : std::string();
		}

		int gameCubeLanguage()
		{
			constexpr std::pair<const char*, int> languages[] = {
				{ "en_US", 0 },
				{ "de_DE", 1 },
				{ "fr_FR", 2 },
				{ "es_ES", 3 },
				{ "it_IT", 4 },
				{ "nl_NL", 5 },
			};
			std::string code = localeCode();
			for (const auto& [locale, value] : languages)
				if (code == locale)
					return value;
			return 0;
		}

		int wiiLanguage()
		{
			constexpr std::pair<const char*, int> languages[] = {
				{ "ja_JP", 0 },
				{ "en_US", 1 },
				{ "de_DE", 2 },
				{ "fr_FR", 3 },
				{ "es_ES", 4 },
				{ "it_IT", 5 },
				{ "nl_NL", 6 },
				{ "zh_CN", 7 },
				{ "zh_TW", 8 },
				{ "ko_KR", 9 },
			};
			std::string code = localeCode();
			for (const auto& [locale, value] : languages)
				if (code == locale)
					return value;
			return 1;
		}
	}   // namespace

	fs::path DolphinGenerator::userDirectory(const LaunchContext& ctx)
	{
		return ctx.paths.configFor("dolphin");
	}

	bool DolphinGenerator::emulatedWiimotes(const LaunchContext& ctx)
	{
		return ctx.settings.getBool("emulatedwiimotes", true);
	}

	void DolphinGenerator::writeSettings(const LaunchContext& ctx, IniFile& dolphin, IniFile& gfx)
	{
		const Settings& s = ctx.settings;
		bool wii = ctx.game.system == "wii";

		// [General], [Interface], [Analytics], [Display]
		// Dolphin has no auto-increment setting: the incremental save states are the hotkeys
		// writeHotkeys() picks. Older versions of ES wrote one; drop it.
		dolphin.remove("General", "AutoIncrementSlot");
		dolphin.set("General", "ISOPath0", ctx.game.rom.parent_path().string());
		dolphin.set("General", "ISOPaths", "1");
		dolphin.set("Analytics", "PermissionAsked", "True");
		dolphin.set("Interface", "UsePanicHandlers", "False");
		dolphin.set("Interface", "ConfirmStop", "False");
		dolphin.set("Interface", "OnScreenDisplayMessages",
		    boolString(s.getBool("ShowDpMsg", false) || s.getBool("retroachievements", false)));
		dolphin.remove("Display", "RenderToMain");
		dolphin.set("Display", "Fullscreen", "True");

		// [Core]
		dolphin.set("Core", "EnableCheats", boolString(s.getBool("enable_cheats", false)));
		dolphin.set("Core", "FastDiscSpeed", boolString(s.getBool("enable_fastdisc", false)));
		dolphin.set("Core", "CPUThread", boolString(s.getBool("dual_core", true)));
		dolphin.set("Core", "SyncGPU", boolString(s.getBool("gpu_sync", false)));
		dolphin.set("Core", "MMU", boolString(s.getBool("enable_mmu", false)));
		dolphin.set("Core", "SelectedLanguage", s.getString("gamecube_language", std::to_string(gameCubeLanguage())));
		dolphin.set("Core", "GFXBackend", lower(s.getString("gfxbackend")) == "vulkan" ? "Vulkan" : "OGL");
		dolphin.set("Core", "AutoDiscChange", "True");
		// the GameCube boot animation when asked for and its IPL is there
		bool ipl = false;
		for (const char* region : { "USA", "EUR", "JAP" })
		{
			std::error_code ec;
			ipl = ipl || fs::is_regular_file(userDirectory(ctx) / "GC" / region / "IPL.bin", ec);
		}
		dolphin.set("Core", "SkipIPL", boolString(!(s.getBool("dolphin_SkipIPL", false) && ipl)));
		dolphin.set("Core", "WiimoteContinuousScanning", boolString(wii && !emulatedWiimotes(ctx)));

		// the GameCube ports: a standard pad on each, none on the Wii when the pads are Wii Remotes
		for (int port = 0; port < 4; ++port)
		{
			std::string value = s.getString("dolphin_port_" + std::to_string(port + 1) + "_type");
			if (value == "6a" || value == "6b" || value == "6c")
				value = "6";
			if (value.empty())
				value = (wii && emulatedWiimotes(ctx)) ? "0" : "6";
			dolphin.set("Core", "SIDevice" + std::to_string(port), value);
		}

		// [DSP]: Dolby Pro Logic II needs the LLE audio
		bool dpl2 = s.getBool("dplii", false);
		dolphin.set("DSP", "Backend", "Cubeb");
		dolphin.set("Core", "DPL2Decoder", boolString(dpl2));
		dolphin.set("Core", "DSPHLE", boolString(!dpl2));
		dolphin.set("DSP", "EnableJIT", boolString(dpl2));

		// GFX.ini
		gfx.set("Settings", "AspectRatio", s.getString("dolphin_aspect_ratio", "0"));
		gfx.set("Settings", "ShowFPS", boolString(s.getBool("showFPS", false)));
		bool hires = s.getBool("hires_textures", false);
		gfx.set("Settings", "HiresTextures", boolString(hires));
		gfx.set("Settings", "CacheHiresTextures", boolString(hires));
		// a widescreen cheat is better than the hack
		gfx.set("Settings", "wideScreenHack", boolString(s.getBool("widescreen_hack", false) && !s.getBool("enable_cheats", false)));
		std::string ubershaders = s.getString("ubershaders", "no_ubershader");
		gfx.set("Settings", "ShaderCompilationMode", ubershaders == "no_ubershader" ? "0" : ubershaders);
		gfx.set("Settings", "WaitForShadersBeforeStarting",
		    boolString(s.getBool("wait_for_shaders", false) && lower(s.getString("gfxbackend")) == "vulkan"));
		gfx.set("Settings", "InternalResolution", s.getString("internal_resolution", "1"));
		gfx.set("Settings", "MSAA", s.getString("antialiasing", "0"));
		gfx.set("Settings", "SSAA", boolString(s.getBool("use_ssaa", false)));
		gfx.set("Hardware", "VSync", boolString(s.getBool("vsync", true)));
		gfx.set("Enhancements", "MaxAnisotropy", s.getString("anisotropic_filtering", "-1"));
		const std::string shaderSetting = s.getString("dolphin_shaderset", "");
		if (!shaderSetting.empty())
		{
			const std::string postShader = shaderName(shaderSetting);
			if (postShader.empty())
				gfx.remove("Enhancements", "PostProcessingShader");
			else
				gfx.set("Enhancements", "PostProcessingShader", postShader);
		}
		gfx.set("Hacks", "VISkip", boolString(s.getBool("vbi_hack", false)));
		gfx.set("Hacks", "FastTextureSampling", boolString(!s.getBool("manual_texture_sampling", false)));

		constexpr std::pair<const char*, const char*> perfHacks[] = {
			{ "Hacks", "BBoxEnable" },
			{ "Hacks", "DeferEFBCopies" },
			{ "Hacks", "EFBEmulateFormatChanges" },
			{ "Hacks", "EFBScaledCopy" },
			{ "Hacks", "EFBToTextureEnable" },
			{ "Hacks", "SkipDuplicateXFBs" },
			{ "Hacks", "XFBToTextureEnable" },
			{ "Enhancements", "ForceTextureFiltering" },
			{ "Enhancements", "ArbitraryMipmapDetection" },
			{ "Enhancements", "DisableCopyFilter" },
			{ "Enhancements", "ForceTrueColor" },
		};
		if (s.getBool("perf_hacks", false))
		{
			constexpr const char* values[] = { "False", "True", "False", "True", "True", "True", "True", "2", "True", "True", "True" };
			for (size_t i = 0; i < std::size(perfHacks); ++i)
				gfx.set(perfHacks[i].first, perfHacks[i].second, values[i]);
		}
		else
		{
			for (const auto& [section, key] : perfHacks)
				gfx.remove(section, key);
		}
	}

	void DolphinGenerator::writeAchievements(const LaunchContext& ctx, IniFile& ini)
	{
		const Settings& s = ctx.settings;
		ini.removeSection("Achievements");

		if (!s.getBool("retroachievements", false))
		{
			ini.set("Achievements", "Enabled", "False");
			return;
		}

		ini.set("Achievements", "Enabled", "True");
		ini.set("Achievements", "Username", s.getString("retroachievements.username"));
		ini.set("Achievements", "ApiToken", s.getString("retroachievements.token"));
		ini.set("Achievements", "HardcoreEnabled", boolString(s.getBool("retroachievements.hardcore", false)));
		ini.set("Achievements", "EncoreEnabled", boolString(s.getBool("retroachievements.encore", false)));
		ini.set("Achievements", "ChallengeIndicatorsEnabled", boolString(s.getBool("retroachievements.challenge_indicators", false)));
		ini.set("Achievements", "LeaderboardTrackerEnabled", boolString(s.getBool("retroachievements.leaderboards", false)));
		ini.set("Achievements", "UnofficialEnabled", boolString(s.getBool("retroachievements.unofficial", false)));
		ini.set("Achievements", "ProgressEnabled", boolString(s.getBool("retroachievements.verbose", false)));
	}

	// Load the four config files, write them from the context, then link the memory card
	// and NAND folders under the save tree before starting the emulator. The shader is
	// written next to the user folder, and the Wii's SYSCONF values are passed with -C
	// so that the console boots with the player's region and sensor bar settings.
	Command DolphinGenerator::configure(const LaunchContext& ctx)
	{
		if (ctx.game.system != "gamecube" && ctx.game.system != "wii")
			throw LaunchError(ErrorCode::InvalidConfiguration, "Dolphin runs GameCube and Wii games, not \"" + ctx.game.system + "\".");

		fs::path user = userDirectory(ctx);
		fs::path config = user / "Config";
		bool wii = ctx.game.system == "wii";

		auto program = util::emulatorCommand(ctx, "dolphin", { "dolphin-emu" }, { user, ctx.paths.saves, ctx.paths.screenshots, ctx.game.rom.parent_path() });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "Dolphin is not installed: install it from the emulator catalog or with your package manager.");

		IniFile dolphin = IniFile::load(config / "Dolphin.ini");
		IniFile gfx = IniFile::load(config / "GFX.ini");
		writeSettings(ctx, dolphin, gfx);

		IniFile pads = IniFile::load(config / "GCPadNew.ini");
		writeGameCubePads(ctx, pads);
		IniFile wiimotes = IniFile::load(config / "WiimoteNew.ini");
		if (wii)
			writeWiimotes(ctx, wiimotes);

		IniFile hotkeys;
		writeHotkeys(ctx, hotkeys);
		IniFile achievements;
		writeAchievements(ctx, achievements);

		try
		{
			dolphin.save(config / "Dolphin.ini");
			gfx.save(config / "GFX.ini");
			pads.save(config / "GCPadNew.ini");
			if (wii)
				wiimotes.save(config / "WiimoteNew.ini");
			hotkeys.save(config / "Hotkeys.ini");
			achievements.save(config / "RetroAchievements.ini");
			writeShader(user, shaderName(ctx.settings.getString("dolphin_shaderset", "")));

			// memory cards, the Wii's NAND and the states where ES keeps saves
			util::linkDirectory(user / "GC", ctx.paths.saves / "gamecube" / "GC");
			util::linkDirectory(user / "Wii", ctx.paths.saves / "wii" / "Wii");
			util::linkDirectory(user / "StateSaves", ctx.paths.saves / "dolphin" / "StateSaves");
			util::linkDirectory(user / "ScreenShots", ctx.paths.screenshots);
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the Dolphin configuration: ") + e.what());
		}

		Command cmd;
		if (auto bezel = decorations::find(ctx, decorations::Kind::Image, decorations::Scope::Standalone))
			cmd.bezelOverlay = *bezel;
		cmd.argv = *program;
		// -b: batch, Dolphin exits with the game
		cmd.argv.insert(cmd.argv.end(), { "-b", "-u", user.string() });

		if (wii)
		{
			// the Wii's own settings, written to its SYSCONF when the game boots
			cmd.argv.insert(cmd.argv.end(), {
			                                    "-C",
			                                    "SYSCONF.IPL.AR=" + std::string(ctx.settings.getString("tv_mode") == "1" ? "1" : "0"),
			                                    "-C",
			                                    "SYSCONF.IPL.LNG=" + ctx.settings.getString("wii_language", std::to_string(wiiLanguage())),
			                                    "-C",
			                                    "SYSCONF.BT.BAR=" + std::string(ctx.settings.getString("sensorbar_position") == "1" ? "1" : "0"),
			                                });
		}

		if (!ctx.saveState.file.empty())
			cmd.argv.push_back("--save_state=" + ctx.saveState.file.string());
		cmd.argv.insert(cmd.argv.end(), { "-e", ctx.game.rom.string() });

		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}   // namespace es::launcher::dolphin
