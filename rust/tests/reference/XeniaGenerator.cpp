// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.xenia_edge), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/xenia.rs replaced.
#include "reference/XeniaGenerator.h"

#include "es-launcher/LaunchError.h"
#include "util/EmulatorCommand.h"
#include "util/Gamepad.h"

#include <fstream>

namespace es::launcher::reference
{
	namespace fs = std::filesystem;
	using util::IniFile;
	using util::tomlString;

	namespace
	{
		// Xenia's TOML parser has no bare booleans in the writer the launcher uses, and
		// IniFile stores every value as text, so booleans are spelled out here.
		std::string tomlBool(bool value)
		{
			return value ? "true" : "false";
		}
	}   // namespace

	// Xenia keeps its own data below the launcher's config directory: the config file,
	// the patches and the per-title content all live under this root.
	fs::path XeniaGenerator::dataDirectory(const LaunchContext& ctx)
	{
		return ctx.paths.configFor("xenia-edge") / "Xenia";
	}

	// A .xbox360 file is a playlist, not a disc image: its first line names the file to
	// boot, relative to the playlist itself, and may start with slashes. Follow it so
	// that Xenia receives the real target, and report a missing target as a launch
	// error instead of letting the emulator fail with its own message.
	fs::path XeniaGenerator::resolvePlaylist(const fs::path& rom)
	{
		if (rom.extension() != ".xbox360")
			return rom;

		std::ifstream in(rom);
		std::string line;
		std::getline(in, line);
		while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
			line.pop_back();
		while (!line.empty() && (line.front() == '/' || line.front() == ' '))
			line.erase(line.begin());

		std::error_code ec;
		fs::path target = rom.parent_path() / line;
		if (line.empty() || !fs::exists(target, ec))
			throw LaunchError(ErrorCode::Generic, "The game named in " + rom.filename().string() + " was not found (" + target.string() + ").");
		return target;
	}

	// Write the sections of xenia-edge.config.toml from the launcher settings. The file
	// is grouped by emulator subsystem, as Xenia expects; absent options fall back to
	// values that work on a typical desktop, and the storage roots are always pointed at
	// the launcher's own directories so that saves survive a reinstall.
	void XeniaGenerator::writeSettings(const LaunchContext& ctx, IniFile& toml)
	{
		const Settings& s = ctx.settings;
		std::string refresh = s.getString("xenia_edge_guest_refresh_rate", "60hz");
		std::string scale = s.getString("xenia_edge_resolution_scale", "1");

		// APU: the audio backend is a string enum, and "alsa" is the safe default on Linux.
		toml.set("APU", "apu", tomlString(s.getString("xenia_edge_apu", "alsa")));

		// CPU: do not stop on unimplemented instructions, or many games would never boot.
		toml.set("CPU", "break_on_unimplemented_instructions", "false");
		toml.set("CPU", "disable_context_promotion", tomlBool(s.getBool("xenia_edge_disable_context_promotion", false)));

		toml.set("Content", "license_mask", s.getString("xenia_edge_license", "1"));

		// Console: the guest's region, language and video mode. The resolution is a
		// numbered preset (8 is 1080p), not a pixel size, and 50 Hz mode follows the
		// refresh rate selected for the game.
		toml.set("Console", "internal_display_resolution", s.getString("xenia_edge_resolution", "8"));
		toml.set("Console", "user_country", s.getString("xenia_edge_country", "103"));
		toml.set("Console", "user_language", s.getString("xenia_edge_language", "1"));
		toml.set("Console", "widescreen", tomlBool(s.getBool("xenia_edge_widescreen", true)));
		toml.set("Console", "use_50Hz_mode", tomlBool(refresh == "50hz"));

		// Display: ES starts every emulator fullscreen. Letterboxing keeps the guest's
		// aspect ratio, and the post-process filters are string enums chosen by name.
		toml.set("Display", "fullscreen", "true");
		toml.set("Display", "postprocess_scaling_and_sharpening", tomlString(s.getString("xenia_edge_postprocess_scaling_and_sharpening", "bilinear")));
		toml.set("Display", "postprocess_antialiasing", tomlString(s.getString("xenia_edge_postprocess_antialiasing", "none")));
		toml.set("Display", "postprocess_ffx_cas_additional_sharpness", s.getString("xenia_edge_postprocess_ffx_cas_additional_sharpness", "0.0"));
		toml.set("Display", "postprocess_ffx_fsr_sharpness_reduction", s.getString("xenia_edge_postprocess_ffx_fsr_sharpness_reduction", "0.2"));
		toml.set("Display", "present_letterbox", "true");

		// General: ES owns achievements and presence, so Discord integration stays off.
		toml.set("General", "discord", "false");
		toml.set("General", "apply_patches", tomlBool(s.getBool("xenia_edge_patches", false)));

		// GPU: Vulkan is the only backend xenia-edge ships on Linux. The framerate limit
		// is 0 (unlimited) unless the game needs a fixed rate, and the resolution scale
		// applies to both axes.
		toml.set("GPU", "gpu", tomlString("vulkan"));
		toml.set("GPU", "framerate_limit", s.getString("xenia_edge_vsync_fps", "0"));
		toml.set("GPU", "render_target_path", tomlString(s.getString("xenia_edge_render_target_path", "performance")));
		toml.set("GPU", "occlusion_query", tomlString(s.getString("xenia_edge_occlusion_query", "fast")));
		toml.set("GPU", "precise_interpolation", tomlBool(s.getBool("xenia_edge_precise_interpolation", true)));
		toml.set("GPU", "async_shader_compilation", tomlBool(s.getBool("xenia_edge_async_shader_compilation", true)));
		toml.set("GPU", "draw_resolution_scale_x", scale);
		toml.set("GPU", "draw_resolution_scale_y", scale);
		toml.set("GPU", "guest_display_refresh_cap", tomlBool(refresh != "uncapped"));
		toml.set("GPU.Debug", "texture_cache_memory_limit_hard", s.getString("xenia_edge_limit_hard", "768"));
		toml.set("GPU.Debug", "texture_cache_memory_limit_render_to_texture", s.getString("xenia_edge_limit_render_to_texture", "24"));
		toml.set("GPU.Debug", "texture_cache_memory_limit_soft", s.getString("xenia_edge_limit_soft", "384"));
		toml.set("GPU.Debug", "texture_cache_memory_limit_soft_lifetime", s.getString("xenia_edge_limit_soft_lifetime", "30"));

		// HID: SDL is the only input driver that can see the pads ES configures. The
		// deadzones are percentages, so they keep their decimal spelling.
		toml.set("HID", "hid", tomlString("sdl"));
		toml.set("HID", "left_stick_deadzone_percentage", s.getString("xenia_edge_deadzone_left", "0.0"));
		toml.set("HID", "right_stick_deadzone_percentage", s.getString("xenia_edge_deadzone_right", "0.0"));
		toml.set("HID", "vibration", tomlBool(s.getBool("xenia_edge_vibration", true)));

		// Linux: ES already applies GameMode and MangoHud to the launcher's processes,
		// so Xenia must not wrap itself a second time.
		toml.set("Linux", "use_gamemode", "false");
		toml.set("Linux", "use_mangohud", "false");
		toml.set("Memory", "protect_zero", "false");

		// Storage: keep the emulator's data, the installed content and the shader cache
		// in the launcher's directories, so that a Flatpak or AppImage cannot hide them.
		toml.set("Storage", "storage_root", tomlString(dataDirectory(ctx).string()));
		toml.set("Storage", "content_root", tomlString((ctx.paths.saves / "xbox360").string()));
		toml.set("Storage", "cache_root", tomlString((ctx.paths.cache / "xenia-edge").string()));
		toml.set("Storage", "mount_scratch", "true");
		toml.set("Storage", "mount_cache", tomlBool(s.getBool("xenia_edge_cache", true)));

		toml.set("UI", "guide_button", "false");
		toml.set("UI", "show_achievement_notification", tomlBool(s.getBool("xenia_edge_achievement", false)));

		toml.set("Vulkan", "vulkan_sparse_shared_memory", "false");
		toml.set("Vulkan", "vulkan_allow_present_mode_immediate", tomlBool(!s.getBool("xenia_edge_vsync", true)));
	}

	// Xenia is an x86_64-only emulator, and it needs a readable profile and a writable
	// content root before it starts. Write the config, create the directories it expects,
	// then hand the resolved target to the emulator; the pad environment is shared with
	// the other generators because Xenia reads SDL's controller mapping directly.
	Command XeniaGenerator::configure(const LaunchContext& ctx)
	{
		if (ctx.architecture != Architecture::X86_64)
			throw LaunchError(ErrorCode::Generic, "Xenia only runs on x86_64 computers.");

		fs::path home = ctx.paths.configFor("xenia-edge");
		fs::path saves = ctx.paths.saves / "xbox360";
		fs::path rom = resolvePlaylist(ctx.game.rom);

		auto program = util::emulatorCommand(ctx, "xenia-edge", { "xenia_edge", "xenia-edge" }, { home, saves, ctx.paths.cache, ctx.game.rom.parent_path() });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "Xenia Edge is not installed: install it from the emulator catalog.");

		fs::path configPath = dataDirectory(ctx) / "xenia-edge.config.toml";
		IniFile toml = IniFile::load(configPath);
		writeSettings(ctx, toml);
		try
		{
			for (const fs::path& dir : { saves, ctx.paths.cache / "xenia-edge", dataDirectory(ctx) / "patches" })
				fs::create_directories(dir);
			toml.save(configPath);
		}
		catch (const fs::filesystem_error& e)
		{
			throw LaunchError(ErrorCode::InvalidConfiguration, std::string("Cannot write the Xenia configuration: ") + e.what());
		}

		Command cmd;
		cmd.argv = *program;
		cmd.argv.push_back(rom.string());

		cmd.env["XDG_DATA_HOME"] = home.string();
		util::setPadEnvironment(cmd, ctx.controllers);
		cmd.closeOnHotkey = true;   // no pad hotkeys of its own
		util::forwardEnvironment(cmd);
		return cmd;
	}
}   // namespace es::launcher::reference
