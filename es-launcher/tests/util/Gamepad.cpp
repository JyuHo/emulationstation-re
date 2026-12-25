// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.devices.controller), Copyright (c) 2026 The Batocera Team.

#include "util/Gamepad.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>

namespace es::launcher::util
{
	namespace
	{
		using Utils::RustText::addItem;
		using Utils::RustText::append;
		using Utils::RustText::view;

		// The inputs of a pad as Rust reads them: they point to the names of the pad
		std::vector<EsPadInput> inputsOf(const Controller& pad)
		{
			std::vector<EsPadInput> inputs;
			for (const auto& [name, input] : pad.inputs)
				inputs.push_back({ view(name), static_cast<int32_t>(input.type), input.id, input.value });
			return inputs;
		}
	}   // namespace

	// Translate one ES input name to the logical control it activates. Names the launcher
	// does not know are left unbound, so a pad may expose extra inputs without breaking
	// the launch.
	std::optional<PadControl> padControl(std::string_view esInput)
	{
		const int32_t control = es_pad_control(view(esInput));
		return control < 0 ? std::nullopt : std::optional(static_cast<PadControl>(control));
	}

	// Find the control a shared hotkey is really bound to. ES lets the hotkey reuse the
	// button of another input, while SDL can map "guide" only once; reporting the shared
	// control lets the SDL string skip the duplicate instead of emitting it twice.
	PadControl hotkeyControl(const Controller& pad)
	{
		const std::vector<EsPadInput> inputs = inputsOf(pad);
		return static_cast<PadControl>(es_pad_hotkey({ inputs.data(), inputs.size() }));
	}

	// Build SDL_GAMECONTROLLERCONFIG, one line per pad with a GUID. SDL reads its own
	// controller database first, but this string has priority and describes the pads as
	// they are bound in ES: the same buttons, from the same device nodes. A name that
	// contains a comma would split the CSV field, so commas become dots.
	std::string gameControllerConfig(const std::vector<Controller>& controllers)
	{
		std::string result;
		for (const Controller& pad : controllers)
		{
			if (pad.guid.empty())
				continue;

			if (!result.empty())
				result += '\n';
			const std::vector<EsPadInput> inputs = inputsOf(pad);
			es_pad_sdl_line(view(pad.guid), view(pad.name), { inputs.data(), inputs.size() }, &result, append);
		}
		return result;
	}

	// Drop the CRC of the name of the pad, in the first half of a 32-digit SDL GUID, so that
	// saved and current pads can be compared.
	std::string guidWithoutCrc(std::string_view guid)
	{
		std::string result;
		es_pad_guid_without_crc(view(guid), &result, append);
		return result;
	}

	// Configure SDL in the launched process. HIDAPI is turned off unless the player asked
	// for it: the kernel driver exposes a stable device node, while the HIDAPI GUID of a
	// pad can differ between SDL versions. The controller string is always passed, even
	// when it is empty, so a stale variable from the desktop cannot leak in.
	void setPadEnvironment(Command& cmd, const std::vector<Controller>& controllers)
	{
		std::vector<std::string> variables;   // a name, then its value
		es_pad_environment(&variables, addItem);
		for (size_t i = 0; i + 1 < variables.size(); i += 2)
			cmd.env[variables[i]] = variables[i + 1];
		cmd.env["SDL_GAMECONTROLLERCONFIG"] = gameControllerConfig(controllers);
	}

	// The pad with the lowest player number is the one the emulator should receive as
	// player one. ES may leave gaps in the numbering after a controller is unplugged,
	// so the minimum is used rather than the first entry of the vector.
	const Controller* firstPlayer(const LaunchContext& ctx)
	{
		auto it = std::ranges::min_element(ctx.controllers, {}, &Controller::player);
		return it == ctx.controllers.end() ? nullptr : &*it;
	}
}   // namespace es::launcher::util
