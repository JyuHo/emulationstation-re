// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

#include "dolphin/DolphinGenerator.h"

#include "dolphin/DolphinProfiles.h"
#include "util/Gamepad.h"
#include "util/IniFile.h"

#include <algorithm>
#include <string>
#include <vector>

namespace es::launcher::dolphin
{
	namespace fs = std::filesystem;
	using util::IniFile;
	using util::PadControl;

	namespace
	{
		// An SDL gamepad control as Dolphin names it (InputCommon/ControllerInterface/SDL),
		// quoted for an expression
		std::string control(PadControl c)
		{
			switch (c)
			{
			case PadControl::South:
				return "`Button S`";
			case PadControl::East:
				return "`Button E`";
			case PadControl::West:
				return "`Button W`";
			case PadControl::North:
				return "`Button N`";
			case PadControl::Back:
				return "`Back`";
			case PadControl::Guide:
				return "`Guide`";
			case PadControl::Start:
				return "`Start`";
			case PadControl::LeftStick:
				return "`Thumb L`";
			case PadControl::RightStick:
				return "`Thumb R`";
			case PadControl::LeftShoulder:
				return "`Shoulder L`";
			case PadControl::RightShoulder:
				return "`Shoulder R`";
			case PadControl::DPadUp:
				return "`Pad N`";
			case PadControl::DPadDown:
				return "`Pad S`";
			case PadControl::DPadLeft:
				return "`Pad W`";
			case PadControl::DPadRight:
				return "`Pad E`";
			case PadControl::LeftTrigger:
				return "`Trigger L`";
			case PadControl::RightTrigger:
				return "`Trigger R`";
			}
			return "`Guide`";
		}

		// Dolphin follows XInput: up on a stick is Y+
		struct Stick
		{
			const char* up;
			const char* down;
			const char* left;
			const char* right;
		};
		constexpr Stick leftStick = { "`Left Y+`", "`Left Y-`", "`Left X-`", "`Left X+`" };
		constexpr Stick rightStick = { "`Right Y+`", "`Right Y-`", "`Right X-`", "`Right X+`" };

		void setStick(IniFile& ini, const std::string& section, const std::string& name, const Stick& stick)
		{
			ini.set(section, name + "/Up", stick.up);
			ini.set(section, name + "/Down", stick.down);
			ini.set(section, name + "/Left", stick.left);
			ini.set(section, name + "/Right", stick.right);
		}

		void setDPad(IniFile& ini, const std::string& section, const std::string& name)
		{
			ini.set(section, name + "/Up", control(PadControl::DPadUp));
			ini.set(section, name + "/Down", control(PadControl::DPadDown));
			ini.set(section, name + "/Left", control(PadControl::DPadLeft));
			ini.set(section, name + "/Right", control(PadControl::DPadRight));
		}

		// "SDL/<n>/<name>": n counts the pads of the same name. The name is the one
		// SDL_GAMECONTROLLERCONFIG gives the pad.
		std::string sdlName(const Controller& pad)
		{
			std::string name = pad.name;
			std::ranges::replace(name, ',', '.');
			return name;
		}

		// Dolphin numbers them in the order SDL opened them, the order of their device index
		std::vector<std::string> deviceNames(const std::vector<Controller>& controllers)
		{
			std::vector<std::string> names;
			for (const Controller& pad : controllers)
			{
				std::string name = sdlName(pad);
				auto before = std::ranges::count_if(controllers, [&](const Controller& other)
				    { return sdlName(other) == name && other.deviceIndex < pad.deviceIndex; });
				names.push_back("SDL/" + std::to_string(before) + "/" + name);
			}
			return names;
		}

		// With incremental save states, saving fills an empty slot or replaces the oldest of the
		// ten, so each save keeps the previous ones, and loading takes the newest state, also one
		// saved in an earlier session. Otherwise both use the selected slot.
		const char* hotkeyName(util::HotkeyAction action, bool incremental)
		{
			using util::HotkeyAction;
			switch (action)
			{
			case HotkeyAction::Exit:
				return "General/Exit";
			case HotkeyAction::Menu:
				return "General/Toggle Pause";
			case HotkeyAction::Reset:
				return "General/Reset";
			case HotkeyAction::LoadState:
				return incremental ? "Load Last State/Load State Last 1" : "Load State/Load from Selected Slot";
			case HotkeyAction::SaveState:
				return incremental ? "Other State Hotkeys/Save Oldest State" : "Save State/Save to Selected Slot";
			case HotkeyAction::NextSlot:
				return "Other State Hotkeys/Increase Selected State Slot";
			case HotkeyAction::PreviousSlot:
				return "Other State Hotkeys/Decrease Selected State Slot";
			case HotkeyAction::FastForward:
				return "Emulation Speed/Disable Emulation Speed Limit";
			case HotkeyAction::Screenshot:
				return "General/Take Screenshot";
			case HotkeyAction::Rewind:
				return nullptr;   // Dolphin has none
			}
			return nullptr;
		}

		void setPadTuning(const LaunchContext& ctx, IniFile& ini, const std::string& section, int player)
		{
			std::string deadzone = ctx.settings.getString("deadzone_" + std::to_string(player), "5.0");
			ini.set(section, "Main Stick/Dead Zone", deadzone);
			ini.set(section, "C-Stick/Dead Zone", deadzone);

			std::string gate = ctx.settings.getString("jsgate_size_" + std::to_string(player));
			if (gate == "smaller")
			{
				ini.set(section, "Main Stick/Gate Size", "64.0");
				ini.set(section, "C-Stick/Gate Size", "56.0");
			}
			else if (gate == "larger")
			{
				ini.set(section, "Main Stick/Gate Size", "95.0");
				ini.set(section, "C-Stick/Gate Size", "88.0");
			}
		}
	}   // namespace

	void DolphinGenerator::writeGameCubePads(const LaunchContext& ctx, IniFile& ini)
	{
		auto devices = deviceNames(ctx.controllers);
		const bool useProfiles = ctx.settings.getBool("use_pad_profiles", false);
		const fs::path profiles = userDirectory(ctx) / "Profiles" / "GCPad";

		for (int player = 1; player <= 4; ++player)
			ini.removeSection("GCPad" + std::to_string(player));

		for (size_t i = 0; i < ctx.controllers.size() && i < 4; ++i)
		{
			std::string section = "GCPad" + std::to_string(i + 1);
			ini.set(section, "Device", devices[i]);

			if (useProfiles && applyPadProfile(ini, section, ctx.controllers[i].name, profiles, devices[i]))
				continue;

			// as batocera-launch: the GameCube A and B where the Nintendo layout has them
			ini.set(section, "Buttons/A", control(PadControl::East));
			ini.set(section, "Buttons/B", control(PadControl::South));
			ini.set(section, "Buttons/X", control(PadControl::North));
			ini.set(section, "Buttons/Y", control(PadControl::West));
			ini.set(section, "Buttons/Z", control(PadControl::RightShoulder) + " | " + control(PadControl::LeftShoulder));
			ini.set(section, "Buttons/Start", control(PadControl::Start));
			ini.set(section, "Triggers/L", control(PadControl::LeftTrigger));
			ini.set(section, "Triggers/R", control(PadControl::RightTrigger));
			ini.set(section, "Triggers/L-Analog", control(PadControl::LeftTrigger));
			ini.set(section, "Triggers/R-Analog", control(PadControl::RightTrigger));
			setDPad(ini, section, "D-Pad");
			setStick(ini, section, "Main Stick", leftStick);
			setStick(ini, section, "C-Stick", rightStick);
			if (ctx.settings.getBool("rumble", true))
				ini.set(section, "Rumble/Motor", "`Motor`");
			setPadTuning(ctx, ini, section, static_cast<int>(i) + 1);
		}
	}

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
				setDPad(ini, section, "Classic/D-Pad");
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
			setDPad(ini, section, "D-Pad");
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

	void DolphinGenerator::writeHotkeys(const LaunchContext& ctx, IniFile& ini)
	{
		ini.removeSection("Hotkeys");

		const bool incremental = ctx.settings.getBool("incrementalsavestates", true);
		const Controller* pad = util::firstPlayer(ctx);
		if (pad == nullptr)
		{
			// the keyboard keys batocera-launch uses
			ini.set("Hotkeys", "Device", "XInput2/0/Virtual core pointer");
			ini.set("Hotkeys", "General/Exit", "Escape");
			ini.set("Hotkeys", "General/Toggle Pause", "F10");
			ini.set("Hotkeys", "General/Take Screenshot", "F9");
			ini.set("Hotkeys", hotkeyName(util::HotkeyAction::LoadState, incremental), "F8");
			ini.set("Hotkeys", hotkeyName(util::HotkeyAction::SaveState, incremental), "F5");
			ini.set("Hotkeys", "Other State Hotkeys/Increase Selected State Slot", "@(Shift+F1)");
			ini.set("Hotkeys", "Other State Hotkeys/Decrease Selected State Slot", "@(Shift+F2)");
			ini.set("Hotkeys", "Emulation Speed/Disable Emulation Speed Limit", "Tab");
			return;
		}

		size_t index = static_cast<size_t>(pad - ctx.controllers.data());
		ini.set("Hotkeys", "Device", deviceNames(ctx.controllers)[index]);

		// @(a+b): b pressed while a is held
		std::string hotkey = control(util::hotkeyControl(*pad));
		for (const auto& [action, c] : util::hotkeys)
			if (const char* name = hotkeyName(action, incremental))
				ini.set("Hotkeys", name, "@(" + hotkey + "+" + control(c) + ")");
	}
}   // namespace es::launcher::dolphin
