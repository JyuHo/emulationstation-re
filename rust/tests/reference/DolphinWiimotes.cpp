// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/dolphin_wiimotes.rs replaced.
#include "reference/DolphinGenerator.h"

#include "reference/DolphinPadControls.h"
#include "reference/DolphinProfiles.h"
#include "util/IniFile.h"

namespace es::launcher::reference
{
	namespace fs = std::filesystem;
	using util::IniFile;
	using util::PadControl;

	void DolphinGenerator::writeWiimotes(const LaunchContext& ctx, IniFile& ini)
	{
		auto devices = deviceNames(ctx.controllers);
		bool emulated = emulatedWiimotes(ctx);
		std::string mode = ctx.settings.getString("controller_mode");
		const bool useProfiles = ctx.settings.getBool("use_pad_profiles", false) && mode.empty();
		const fs::path profiles = userDirectory(ctx) / "Profiles" / "Wiimote";

		for (int player = 1; player <= 4; ++player)
		{
			std::string section = "Wiimote" + std::to_string(player);
			ini.removeSection(section);

			// 1: emulated, 2: a real Wii Remote, 0: none
			size_t index = static_cast<size_t>(player - 1);
			if (!emulated)
			{
				ini.set(section, "Source", "2");
				continue;
			}
			if (index >= ctx.controllers.size())
			{
				ini.set(section, "Source", "0");
				continue;
			}

			ini.set(section, "Source", "1");
			ini.set(section, "Device", devices[index]);

			if (useProfiles && applyPadProfile(ini, section, ctx.controllers[index].name, profiles, devices[index]))
				continue;

			if (mode == "cc" || mode == "pro")
			{
				ini.set(section, "Extension", "Classic");
				ini.set(section, "Classic/Buttons/A", control(PadControl::East));
				ini.set(section, "Classic/Buttons/B", control(PadControl::South));
				ini.set(section, "Classic/Buttons/X", control(PadControl::North));
				ini.set(section, "Classic/Buttons/Y", control(PadControl::West));
				ini.set(section, "Classic/Buttons/-", control(PadControl::Back));
				ini.set(section, "Classic/Buttons/+", control(PadControl::Start));
				setStick(ini, section, "Classic/D-Pad", dPad);
				setStick(ini, section, "Classic/Left Stick", leftStick);
				setStick(ini, section, "Classic/Right Stick", rightStick);

				// the Classic Controller has its shoulders where the Pro has its triggers
				bool classic = mode == "cc";
				PadControl l = classic ? PadControl::LeftTrigger : PadControl::LeftShoulder;
				PadControl r = classic ? PadControl::RightTrigger : PadControl::RightShoulder;
				PadControl zl = classic ? PadControl::LeftShoulder : PadControl::LeftTrigger;
				PadControl zr = classic ? PadControl::RightShoulder : PadControl::RightTrigger;
				ini.set(section, "Classic/Triggers/L", control(l));
				ini.set(section, "Classic/Triggers/R", control(r));
				ini.set(section, "Classic/Buttons/ZL", control(zl));
				ini.set(section, "Classic/Buttons/ZR", control(zr));
				continue;
			}

			// the Wii Remote held upright: the pad's south button is A
			bool sideways = mode == "side";
			ini.set(section, "Buttons/A", control(sideways ? PadControl::West : PadControl::South));
			ini.set(section, "Buttons/B", control(sideways ? PadControl::North : PadControl::East));
			ini.set(section, "Buttons/1", control(sideways ? PadControl::South : PadControl::West));
			ini.set(section, "Buttons/2", control(sideways ? PadControl::East : PadControl::North));
			ini.set(section, "Buttons/-", control(PadControl::LeftShoulder));
			ini.set(section, "Buttons/+", control(PadControl::RightShoulder));
			ini.set(section, "Buttons/Home", control(PadControl::Back));
			setStick(ini, section, "D-Pad", dPad);
			if (sideways)
				ini.set(section, "Options/Sideways Wiimote", "1");

			if (mode == "in")
			{
				// the Nunchuk takes the left stick and the triggers; the pointer moves to the right stick
				ini.set(section, "Extension", "Nunchuk");
				ini.set(section, "Nunchuk/Buttons/C", control(PadControl::LeftTrigger));
				ini.set(section, "Nunchuk/Buttons/Z", control(PadControl::RightTrigger));
				setStick(ini, section, "Nunchuk/Stick", leftStick);
				setStick(ini, section, "IR", rightStick);
			}
			else
			{
				ini.set(section, "Extension", "None");
				setStick(ini, section, "IR", leftStick);
				ini.set(section, "Tilt/Forward", rightStick.up);
				ini.set(section, "Tilt/Backward", rightStick.down);
				ini.set(section, "Tilt/Left", rightStick.left);
				ini.set(section, "Tilt/Right", rightStick.right);
				// shaking the remote (spin attacks...) on a trigger
				for (const char* axis : { "Shake/X", "Shake/Y", "Shake/Z" })
					ini.set(section, axis, control(sideways ? PadControl::LeftTrigger : PadControl::RightTrigger));
			}

			if (ctx.settings.getBool("rumble", true))
				ini.set(section, "Rumble/Motor", "`Motor`");
		}
	}
}   // namespace es::launcher::reference
