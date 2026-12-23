// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.stella), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/stella.rs replaced.
#include "reference/StellaGenerator.h"

#include "es-launcher/LaunchError.h"
#include "util/EmulatorCommand.h"
#include "util/Gamepad.h"

namespace es::launcher::reference
{
	Command StellaGenerator::configure(const LaunchContext& ctx)
	{
		auto program = util::emulatorCommand(ctx, "stella", "stella", { ctx.game.rom.parent_path() });
		if (!program)
			throw LaunchError(ErrorCode::EmulatorMissing, "Stella is not installed: install it with your package manager (stella).");

		Command cmd;
		cmd.argv = *program;
		cmd.argv.insert(cmd.argv.end(), { "-fullscreen", "1" });

		const Settings& settings = ctx.settings;
		auto option = [&cmd](const char* name, const std::string& value)
		{
			cmd.argv.insert(cmd.argv.end(), { name, value });
		};

		if (const std::string video = settings.getString("stella_video"); !video.empty() && video != "auto")
			option("-video", video);
		if (settings.isSet("stella_vsync"))
			option("-vsync", settings.getBool("stella_vsync", true) ? "1" : "0");
		if (const std::string filter = settings.getString("stella_tv_filter"); !filter.empty())
			option("-tv.filter", filter);
		if (const std::string scanlines = settings.getString("stella_scanlines"); !scanlines.empty())
			option("-tv.scanlines", scanlines);
		if (settings.isSet("stella_interpolation"))
			option("-tia.inter", settings.getBool("stella_interpolation", false) ? "1" : "0");
		if (settings.isSet("stella_aspect"))
			option("-tia.correct_aspect", settings.getBool("stella_aspect", true) ? "1" : "0");
		if (settings.isSet("stella_stereo"))
			option("-audio.stereo", settings.getBool("stella_stereo", false) ? "1" : "0");
		if (const std::string volume = settings.getString("stella_volume"); !volume.empty())
			option("-audio.volume", volume);

		cmd.argv.push_back(ctx.game.rom.string());

		cmd.closeOnHotkey = true;   // its hotkeys are on the keyboard
		util::setPadEnvironment(cmd, ctx.controllers);
		util::forwardEnvironment(cmd);
		return cmd;
	}
}
