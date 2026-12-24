// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-pcsx2, Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/pcsx2.rs replaced.
#include "reference/Pcsx2Generator.h"

#include "es-launcher/LaunchError.h"
#include "util/Decorations.h"
#include "util/EmulatorCommand.h"
#include "util/Gamepad.h"

#include <algorithm>
#include <vector>

namespace es::launcher::reference
{
	namespace fs = std::filesystem;
	using util::IniFile;
	using util::PadControl;

	namespace
	{
		const char* boolString(bool value)
		{
			return value ? "true" : "false";
		}

		bool isBiosImage(const fs::path& path)
		{
			std::error_code ec;
			if (!fs::is_regular_file(path, ec))
				return false;
			auto size = fs::file_size(path, ec);
			return !ec && size >= 4 * 1024 * 1024 && size <= 8 * 1024 * 1024;
		}
	}   // namespace

	fs::path Pcsx2Generator::dataDirectory(const LaunchContext& ctx)
	{
		return ctx.paths.configFor("pcsx2") / "PCSX2";
	}

	// A PS2 BIOS is a 4 to 8 MiB dump; anything else in the folder (documentation, a
	// readme) is ignored. The preferred name from the previous launch wins when it is
	// still valid, otherwise the alphabetically first image keeps the choice stable.
	std::optional<fs::path> Pcsx2Generator::findBios(const fs::path& dir, const std::string& preferred)
	{
		if (!preferred.empty() && isBiosImage(dir / preferred))
			return dir / preferred;

		std::vector<fs::path> images;
		std::error_code ec;
		for (const auto& entry : fs::directory_iterator(dir, ec))
			if (isBiosImage(entry.path()))
				images.push_back(entry.path());

		if (images.empty())
			return std::nullopt;

		// the same one at every launch
		return *std::ranges::min_element(images);
	}

	void Pcsx2Generator::writeSettings(const LaunchContext& ctx, IniFile& ini)
	{
		const Settings& s = ctx.settings;

		// [UI]
		ini.set("UI", "SettingsVersion", "1");
		ini.set("UI", "SetupWizardIncomplete", "false");
		// ES installs and updates the emulators: no update dialog over the game
		ini.set("AutoUpdater", "CheckAtStartup", "false");
		ini.set("UI", "InhibitScreensaver", "true");
		ini.set("UI", "ConfirmShutdown", "false");
		ini.set("UI", "StartPaused", "false");
		ini.set("UI", "PauseOnFocusLoss", "false");
		ini.set("UI", "StartFullscreen", "true");
		ini.set("UI", "HideMouseCursor", "true");
		ini.set("UI", "RenderToSeparateWindow", "false");
		ini.set("UI", "HideMainWindowWhenRunning", "true");
		ini.set("UI", "DoubleClickTogglesFullscreen", "false");
		for (const char* geometry : { "MainWindowGeometry", "MainWindowState", "DisplayWindowGeometry" })
			ini.remove("UI", geometry);

		// [Folders] and [Filenames]: the BIOS in <bios>/ps2 like batocera, else at the root
		fs::path biosDir = ctx.paths.bios / "ps2";
		std::string preferred = ini.get("Filenames", "BIOS").value_or("");
		auto bios = findBios(biosDir, preferred);
		if (!bios)
		{
			biosDir = ctx.paths.bios;
			bios = findBios(biosDir, preferred);
		}
		if (!bios)
			throw LaunchError(ErrorCode::Generic, "No PlayStation 2 BIOS found in " + (ctx.paths.bios / "ps2").string() + ".");

		fs::path saves = ctx.paths.saves / "ps2";
		ini.remove("Folders", "SaveStates");   // an old spelling
		ini.set("Folders", "Bios", biosDir.string());
		ini.set("Filenames", "BIOS", bios->filename().string());
		ini.set("Folders", "Snapshots", ctx.paths.screenshots.string());
		ini.set("Folders", "Savestates", (saves / "pcsx2" / "sstates").string());
		ini.set("Folders", "MemoryCards", (saves / "pcsx2").string());
		ini.set("Folders", "Cache", (ctx.paths.cache / "pcsx2").string());
		ini.set("Folders", "Videos", (saves / "pcsx2" / "videos").string());

		// [EmuCore]
		ini.set("EmuCore", "EnableDiscordPresence", "false");
		// "Full boot" of ES's menu shows the PS2 BIOS intro, which fast boot skips
		bool fastBoot = s.get("fullboot") ? !s.getBool("fullboot", false) : s.getBool("pcsx2_fastboot", true);
		ini.set("EmuCore", "EnableFastBoot", boolString(fastBoot));
		ini.set("EmuCore", "EnableCheats", s.getString("pcsx2_cheats", "false"));
		ini.set("EmuCore", "EnableWideScreenPatches", s.getString("pcsx2_EnableWideScreenPatches", "false"));
		ini.set("EmuCore", "EnableNoInterlacingPatches", s.getString("pcsx2_interlacing_patches", "false"));
		ini.set("EmuCore", "AutoIncrementSlot", boolString(s.getBool("incrementalsavestates", true)));
		ini.set("EmuCore", "SaveStateOnShutdown", boolString(s.getBool("autosave", false)));

		// [EmuCore/Speedhacks]
		ini.set("EmuCore/Speedhacks", "vuThread", boolString(s.getBool("pcsx2_vuthread", false)));
		ini.set("EmuCore/Speedhacks", "EECycleRate", s.getString("pcsx2_eecyclerate", "0"));

		// [Achievements]
		if (s.getBool("retroachievements", false))
		{
			bool leaderboards = s.getBool("retroachievements.leaderboards", false);
			ini.set("Achievements", "Enabled", "true");
			ini.set("Achievements", "Username", s.getString("retroachievements.username"));
			ini.set("Achievements", "Token", s.getString("retroachievements.token"));
			ini.set("Achievements", "ChallengeMode", boolString(s.getBool("retroachievements.hardcore", false)));
			ini.set("Achievements", "Overlays", boolString(s.getBool("retroachievements.challenge_indicators", false)));
			ini.set("Achievements", "LeaderboardNotifications", boolString(leaderboards));
			ini.set("Achievements", "LBOverlays", boolString(leaderboards));
			ini.set("Achievements", "EncoreMode", boolString(s.getBool("retroachievements.encore", false)));
			ini.set("Achievements", "UnofficialTestMode", boolString(s.getBool("retroachievements.unofficial", false)));
		}
		else
			ini.set("Achievements", "Enabled", "false");
		ini.set("Achievements", "Notifications", "true");
		ini.set("Achievements", "SoundEffects", "true");

		// [EmuCore/GS]: -1 automatic, 12 OpenGL, 13 software, 14 Vulkan
		ini.set("EmuCore/GS", "Renderer", s.getString("pcsx2_gfxbackend", "-1"));
		ini.set("EmuCore/GS", "AspectRatio", s.getString("pcsx2_ratio", "Auto 4:3/3:2"));
		ini.set("EmuCore/GS", "VsyncEnable", s.getString("pcsx2_vsync", "0"));
		ini.set("EmuCore/GS", "upscale_multiplier", s.getString("pcsx2_resolution", "1"));
		ini.set("EmuCore/GS", "fxaa", s.getString("pcsx2_fxaa", "false"));
		ini.set("EmuCore/GS", "FMVAspectRatioSwitch", s.getString("pcsx2_fmv_ratio", "Off"));
		std::string mipmap = boolString(s.getString("pcsx2_mipmapping") != "0");
		ini.set("EmuCore/GS", "mipmap", mipmap);
		ini.set("EmuCore/GS", "hw_mipmap", mipmap);
		ini.set("EmuCore/GS", "TriFilter", s.getString("pcsx2_trilinear_filtering", "-1"));
		ini.set("EmuCore/GS", "MaxAnisotropy", s.getString("pcsx2_anisotropic_filtering", "0"));
		ini.set("EmuCore/GS", "dithering_ps2", s.getString("pcsx2_dithering", "2"));
		ini.set("EmuCore/GS", "texture_preloading", s.getString("pcsx2_texture_loading", "2"));
		ini.set("EmuCore/GS", "deinterlace_mode", s.getString("pcsx2_deinterlacing", "0"));
		ini.set("EmuCore/GS", "pcrtc_antiblur", s.getString("pcsx2_blur", "true"));
		ini.set("EmuCore/GS", "IntegerScaling", s.getString("pcsx2_scaling", "false"));
		ini.set("EmuCore/GS", "accurate_blending_unit", s.getString("pcsx2_blending", "1"));
		ini.set("EmuCore/GS", "filter", s.getString("pcsx2_texture_filtering", "2"));
		ini.set("EmuCore/GS", "linear_present_mode", s.getString("pcsx2_bilinear_filtering", "1"));
		ini.set("EmuCore/GS", "LoadTextureReplacements", s.getString("pcsx2_texture_replacements", "false"));
		ini.set("EmuCore/GS", "OsdMessagesPos",
		    s.getString("pcsx2_osd_messages") == "false" ? "0" : s.getString("pcsx2_osd_messages_position", "2"));
		ini.set("EmuCore/GS", "OsdPerformancePos", s.getString("pcsx2_osd_performance_position", "0"));
		std::string crop = s.getBool("pcsx2_crop_overscan", false) ? "3" : "0";
		for (const char* side : { "CropLeft", "CropTop", "CropRight", "CropBottom" })
			ini.set("EmuCore/GS", side, crop);
		ini.set("EmuCore/GS", "TVShader", s.getString("pcsx2_shaderset", "0"));

		// [GameList]
		ini.set("GameList", "RecursivePaths", ctx.game.rom.parent_path().string());

		writeControllers(ctx, ini);
	}

	Command Pcsx2Generator::configure(const LaunchContext& ctx)
	{
		if (ctx.architecture != Architecture::X86_64)
			throw LaunchError(ErrorCode::Generic, "PCSX2 only runs on x86_64 computers.");

		fs::path home = ctx.paths.configFor("pcsx2");
		fs::path saves = ctx.paths.saves / "ps2";

		auto program = util::emulatorCommand(ctx, "pcsx2", { "pcsx2-qt", "pcsx2" }, { home, saves, ctx.paths.bios, ctx.paths.screenshots, ctx.paths.cache, ctx.game.rom.parent_path() });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "PCSX2 is not installed: install it from the emulator catalog or with your package manager.");

		// The Qt build of PCSX2 reads its ini from PCSX2/inis, below the config home the
		// launcher sets in the environment; missing keys keep the values already there.
		fs::path iniPath = dataDirectory(ctx) / "inis" / "PCSX2.ini";
		IniFile ini = IniFile::load(iniPath);
		writeSettings(ctx, ini);

		try
		{
			for (const fs::path& dir : { saves / "pcsx2" / "sstates", ctx.paths.screenshots, ctx.paths.cache / "pcsx2" })
				fs::create_directories(dir);
			ini.save(iniPath);
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the PCSX2 configuration: ") + e.what());
		}

		Command cmd;
		if (auto bezel = decorations::find(ctx, decorations::Kind::Image, decorations::Scope::Standalone))
			cmd.bezelOverlay = *bezel;
		cmd.argv = *program;
		cmd.argv.insert(cmd.argv.end(), { "-nogui", "-fullscreen" });
		if (!ctx.saveState.file.empty())
			cmd.argv.insert(cmd.argv.end(), { "-statefile", ctx.saveState.file.string() });
		cmd.argv.insert(cmd.argv.end(), { "--", ctx.game.rom.string() });

		cmd.env["XDG_CONFIG_HOME"] = home.string();
		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}   // namespace es::launcher::reference
