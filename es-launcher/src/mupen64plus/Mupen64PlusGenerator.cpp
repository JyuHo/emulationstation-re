// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_mupen64plus), Copyright (c) 2026 The Batocera Team.

#include "mupen64plus/Mupen64PlusGenerator.h"

#include "es-launcher/LaunchError.h"
#include "mupen64plus/Mupen64PlusInput.h"
#include "util/EmulatorCommand.h"
#include "util/Gamepad.h"

#include <algorithm>

namespace es::launcher::mupen64plus
{
	namespace fs = std::filesystem;
	using util::IniFile;

	ES_LAUNCHER_REGISTER_GENERATOR("mupen64plus", Mupen64PlusGenerator)

	namespace
	{
		const char* boolString(bool value)
		{
			return value ? "True" : "False";
		}
	}   // namespace

	fs::path Mupen64PlusGenerator::settingsPath(const LaunchContext& ctx)
	{
		return ctx.paths.configFor("mupen64plus") / "mupen64plus.cfg";
	}

	// Write mupen64plus.cfg. The file is shared by the emulator core and its plugins, and
	// each section begins with a Version key: without it the core ignores the rest of the
	// section, which is why every section written here has one. Unknown keys and the
	// player's own edits are left in place, and the launcher only overwrites the options
	// it owns. Paths point at the ES directories so that saves and screenshots survive a
	// reinstall of the emulator.
	void Mupen64PlusGenerator::writeSettings(const LaunchContext& ctx, IniFile& ini)
	{
		const Settings& s = ctx.settings;
		fs::path saves = ctx.paths.saves / "n64";
		fs::path home = ctx.paths.configFor("mupen64plus");

		// Pad hotkeys are ES's (hotkey + start closes the game), not Mupen64Plus's: clear
		// every joy mapping the core would otherwise handle, and let ES see the hotkey.
		ini.set("CoreEvents", "Version", "1");
		for (const char* event : { "Stop", "Save State", "Load State", "Screenshot", "Increment Slot", "Fast Forward", "Reset", "Pause" })
			ini.set("CoreEvents", std::string("Joy Mapping ") + event, "");

		// Version matters: without it Mupen64Plus drops the section
		ini.set("Core", "Version", "1.01");
		ini.set("Core", "ScreenshotPath", ctx.paths.screenshots.string());
		ini.set("Core", "SaveStatePath", saves.string());
		ini.set("Core", "SaveSRAMPath", saves.string());
		ini.set("Core", "SharedDataPath", home.string());
		ini.set("Core", "SaveFilenameFormat", "1000");   // states named after the ROM
		ini.set("Core", "DisableExtraMem", boolString(s.getBool("mupen64plus_DisableExtraMem")));
		ini.set("Core", "AutoStateSlotIncrement", boolString(s.getBool("incrementalsavestates", true)));
		if (ctx.saveState.slot)
			ini.set("Core", "CurrentStateSlot", std::to_string(*ctx.saveState.slot));

		// Audio: synchronization is off by default because it causes crackling on many
		// setups; the buffer sizes follow the named setting, from Low (small latency) to
		// Very High (large, for slow machines).
		ini.set("Audio-SDL", "AUDIO_SYNC", boolString(s.getBool("mupen64plus_AudioSync")));
		std::string buffer = s.getString("mupen64plus_AudioBuffer", "Medium");
		const char* primary = "8192";
		const char* target = "2048";
		const char* secondary = "1024";
		if (buffer == "Very High")
			primary = "16384", target = "4096", secondary = "2048";
		else if (buffer == "High")
			primary = "16384";
		else if (buffer == "Low")
			primary = "4096", target = "1024", secondary = "512";
		ini.set("Audio-SDL", "PRIMARY_BUFFER_SIZE", primary);
		ini.set("Audio-SDL", "PRIMARY_BUFFER_TARGET", target);
		ini.set("Audio-SDL", "SECONDARY_BUFFER_SIZE", secondary);

		// The window: the screen ES runs on, in landscape. Mupen64Plus wants a width and
		// height, and ES may be running on a rotated display, so the larger side is the
		// width. The video plugins each have their own section and all of them get a
		// Version, even the ones not selected as the core.
		ini.set("Video-General", "Version", "1");
		if (ctx.screenWidth > 0 && ctx.screenHeight > 0)
		{
			ini.set("Video-General", "ScreenWidth", std::max(ctx.screenWidth, ctx.screenHeight));
			ini.set("Video-General", "ScreenHeight", std::min(ctx.screenWidth, ctx.screenHeight));
		}
		ini.set("Video-General", "Fullscreen", "True");
		ini.set("Video-General", "VerticalSync", "True");
		ini.set("Video-Rice", "Version", "1");
		ini.set("Video-Glide64mk2", "Version", "1");

		// Aspect ratio: the emulator's own option wins over the ES ratio. Each video plugin
		// spells the ratio differently (an aspect index for GLideN64, adjust flags for
		// Glide64mk2), so the choice is translated for all of them; -1 leaves the plugin's
		// automatic behavior alone.
		std::string ratio = s.getString("mupen64plus_ratio", s.getString("ratio"));
		const char* adjust = "-1";
		const char* glideAspect = "-1";
		const char* glidenAspect = "3";
		if (ratio == "16/9")
			adjust = "1", glideAspect = "1", glidenAspect = "2";
		else if (ratio == "4/3")
			adjust = "0", glideAspect = "0", glidenAspect = "1";
		ini.set("Video-Glide64mk2", "adjust_aspect", adjust);
		ini.set("Video-Glide64mk2", "aspect", glideAspect);
		ini.set("Video-GLideN64", "AspectRatio", glidenAspect);

		// Texture filtering: Rice's mip-mapping mode is a small number, while Glide64mk2
		// expects a filtering enum, so each value is mapped by hand. Anisotropic filtering
		// and antialiasing are passed through as the plugin's own numbers; the GLideN64
		// hires option is a boolean rather than a flag.
		std::string mipmapping = s.getString("mupen64plus_Mipmapping", "0");
		ini.set("Video-Rice", "Mipmapping", mipmapping);
		ini.set("Video-Glide64mk2", "filtering", mipmapping == "1" ? "2" : mipmapping == "2" || mipmapping == "3" ? "1"
		                                                                                                          : "-1");

		std::string anisotropic = s.getString("mupen64plus_Anisotropic", "0");
		ini.set("Video-Rice", "AnisotropicFiltering", anisotropic);
		ini.set("Video-Glide64mk2", "wrpAnisotropic", boolString(anisotropic != "0"));
		ini.set("Video-GLideN64", "anisotropy", anisotropic);

		std::string antialiasing = s.getString("mupen64plus_AntiAliasing", "0");
		ini.set("Video-Rice", "MultiSampling", antialiasing);
		ini.set("Video-Glide64mk2", "wrpAntiAliasing", antialiasing);
		ini.set("Video-GLideN64", "MultiSampling", antialiasing);

		// GLideN64: 0 renders at the screen resolution, else a multiple of the N64's
		ini.set("Video-GLideN64", "UseNativeResolutionFactor", s.getString("mupen64plus_NativeResFactor", "0"));

		bool hires = s.getBool("mupen64plus_LoadHiResTextures");
		ini.set("Video-Rice", "LoadHiResTextures", boolString(hires));
		ini.set("Video-Glide64mk2", "ghq_hirs", hires ? "1" : "0");
		ini.set("Video-GLideN64", "txHiresEnable", boolString(hires));

		ini.set("Video-Rice", "TextureEnhancement", s.getString("mupen64plus_TextureEnhancement", "0"));

		// Glide64mk2 frame skipping: "automatic" skips up to 5 frames when needed
		std::string frameskip = s.getString("mupen64plus_frameskip", "0");
		ini.set("Video-Glide64mk2", "autoframeskip", frameskip == "automatic" ? "1" : "0");
		ini.set("Video-Glide64mk2", "maxframeskip", frameskip == "automatic" ? "5" : frameskip);
		ini.set("Video-Glide64mk2", "fb_read_always", s.getString("mupen64plus_fb_read_always", "-1"));

		bool fps = s.getBool("showFPS");
		ini.set("Video-Rice", "ShowFPS", boolString(fps));
		ini.set("Video-Glide64mk2", "show_fps", fps ? "4" : "8");

		// 64DD: only the disk system needs the IPL ROM from the BIOS folder; every other
		// N64 game leaves it empty, and the disk itself is always selected from the game.
		ini.set("64DD", "IPL-ROM", ctx.game.system == "n64dd" ? (ctx.paths.bios / "64DD_IPL.bin").string() : "");
		ini.set("64DD", "Disk", "");

		writeControllers(ctx, ini);

		// mupen64plus.<section>.<key> = value sets any key of mupen64plus.cfg
		for (const auto& [sectionKey, value] : s.withPrefix("mupen64plus."))
		{
			size_t dot = sectionKey.find('.');
			if (dot != std::string::npos && dot > 0 && dot + 1 < sectionKey.size())
				ini.set(sectionKey.substr(0, dot), sectionKey.substr(dot + 1), value);
		}
	}

	Command Mupen64PlusGenerator::configure(const LaunchContext& ctx)
	{
		fs::path home = ctx.paths.configFor("mupen64plus");
		fs::path saves = ctx.paths.saves / "n64";

		auto program = util::emulatorCommand(ctx, "mupen64plus", "mupen64plus", { home, saves, ctx.paths.bios, ctx.paths.screenshots, ctx.game.rom.parent_path() });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "Mupen64Plus is not installed: install the mupen64plus package of your distribution.");

		IniFile ini = IniFile::load(settingsPath(ctx));
		writeSettings(ctx, ini);
		try
		{
			for (const fs::path& dir : { saves, ctx.paths.screenshots })
				fs::create_directories(dir);
			ini.save(settingsPath(ctx));
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the Mupen64Plus configuration: ") + e.what());
		}

		Command cmd;
		cmd.argv = *program;
		cmd.argv.insert(cmd.argv.end(), { "--configdir", home.string(), "--datadir", home.string() });

		// the video plugin chosen as the core: Batocera's names are the plugins' own
		if (!ctx.core.empty() && ctx.core != "mupen64plus")
			cmd.argv.insert(cmd.argv.end(), { "--gfx", "mupen64plus-video-" + ctx.core });

		if (!ctx.saveState.file.empty())
			cmd.argv.insert(cmd.argv.end(), { "--savestate", ctx.saveState.file.string() });

		std::string cheats = ctx.settings.getString("mupen64plus_cheats");
		if (!cheats.empty())
			cmd.argv.insert(cmd.argv.end(), { "--cheats", cheats });

		cmd.argv.push_back(ctx.game.rom.string());

		cmd.closeOnHotkey = true;   // its own hotkeys are on the keyboard
		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}   // namespace es::launcher::mupen64plus
