// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

#pragma once

#include "es-launcher/LaunchContext.h"
#include "util/Gamepad.h"

#include <string>
#include <vector>

namespace es::launcher::util
{
	class IniFile;
}

namespace es::launcher::reference
{
	// The pad bindings shared by the GameCube pads, the Wii Remotes and the hotkeys
	// (DolphinControllers.cpp, DolphinWiimotes.cpp).

	// An SDL gamepad control as Dolphin names it (InputCommon/ControllerInterface/SDL),
	// quoted for an expression
	std::string control(util::PadControl c);

	// Four directions, in the order up, down, left, right. Dolphin follows XInput: up on a
	// stick is Y+.
	struct Stick
	{
		const char* up;
		const char* down;
		const char* left;
		const char* right;
	};
	inline constexpr Stick leftStick = { "`Left Y+`", "`Left Y-`", "`Left X-`", "`Left X+`" };
	inline constexpr Stick rightStick = { "`Right Y+`", "`Right Y-`", "`Right X-`", "`Right X+`" };
	inline constexpr Stick dPad = { "`Pad N`", "`Pad S`", "`Pad W`", "`Pad E`" };
	// the keys a stick is written under: <name>/Up..., or <name>/Forward... for the tilt
	inline constexpr Stick directions = { "/Up", "/Down", "/Left", "/Right" };
	inline constexpr Stick tiltDirections = { "/Forward", "/Backward", "/Left", "/Right" };

	void setStick(util::IniFile& ini, const std::string& section, const std::string& name, const Stick& stick,
	    const Stick& keys = directions);

	// "SDL/<n>/<name>" for each pad: n counts the pads of the same name before it, as Dolphin
	// numbers them in the order SDL opened them, the order of their device index
	std::vector<std::string> deviceNames(const std::vector<Controller>& controllers);

	// The motor of the pad, unless the "rumble" option is off
	void setRumble(const LaunchContext& ctx, util::IniFile& ini, const std::string& section);
}   // namespace es::launcher::reference
