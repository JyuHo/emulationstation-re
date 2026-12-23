// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-pcsx2, Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/pcsx2_pads.rs replaced.
#include "reference/Pcsx2Generator.h"

#include "util/Gamepad.h"

#include <algorithm>
#include <string>

namespace es::launcher::reference
{
	using util::IniFile;
	using util::PadControl;

	namespace
	{
		// DualShock 2 control -> SDL gamepad control, as PCSX2 names it
		constexpr std::pair<const char*, const char*> padBindings[] = {
			{ "Up", "DPadUp" },
			{ "Right", "DPadRight" },
			{ "Down", "DPadDown" },
			{ "Left", "DPadLeft" },
			{ "Triangle", "FaceNorth" },
			{ "Circle", "FaceEast" },
			{ "Cross", "FaceSouth" },
			{ "Square", "FaceWest" },
			{ "Select", "Back" },
			{ "Start", "Start" },
			{ "L1", "LeftShoulder" },
			{ "L2", "+LeftTrigger" },
			{ "R1", "RightShoulder" },
			{ "R2", "+RightTrigger" },
			{ "L3", "LeftStick" },
			{ "R3", "RightStick" },
			{ "LUp", "-LeftY" },
			{ "LRight", "+LeftX" },
			{ "LDown", "+LeftY" },
			{ "LLeft", "-LeftX" },
			{ "RUp", "-RightY" },
			{ "RRight", "+RightX" },
			{ "RDown", "+RightY" },
			{ "RLeft", "-RightX" },
			{ "Analog", "Guide" },
			{ "LargeMotor", "LargeMotor" },
			{ "SmallMotor", "SmallMotor" },
		};

		constexpr std::pair<const char*, const char*> padOptions[] = {
			{ "Type", "DualShock2" },
			{ "InvertL", "0" },
			{ "InvertR", "0" },
			{ "Deadzone", "0" },
			{ "AxisScale", "1.33" },
			{ "TriggerDeadzone", "0" },
			{ "TriggerScale", "1" },
			{ "LargeMotorScale", "1" },
			{ "SmallMotorScale", "1" },
			{ "ButtonDeadzone", "0" },
			{ "PressureModifier", "0.5" },
		};

		// Sony pads SDL drives better in its enhanced mode (batocera-launch's list)
		constexpr const char* sonyGuids[] = {
			"030000004c0500006802000011010000",
			"030000004c0500006802000011810000",
			"050000004c0500006802000000800000",
			"050000004c0500006802000000000000",
			"030000004c050000c405000011810000",
			"050000004c050000c405000000810000",
			"030000004c050000cc09000011010000",
			"050000004c050000cc09000000010000",
			"030000004c050000cc09000011810000",
			"050000004c050000cc09000000810000",
			"030000004c050000a00b000011010000",
			"030000004c050000a00b000011810000",
			"030000004c050000e60c000011810000",
			"050000004c050000e60c000000810000",
		};

		// Without a pad, the keyboard keys batocera-launch uses
		constexpr std::pair<const char*, const char*> keyboardHotkeys[] = {
			{ "ShutdownVM", "Keyboard/Alt & Keyboard/F4" },
			{ "OpenPauseMenu", "Keyboard/Escape" },
			{ "LoadStateFromSlot", "Keyboard/F3" },
			{ "SaveStateToSlot", "Keyboard/F1" },
			{ "NextSaveStateSlot", "Keyboard/F2" },
			{ "PreviousSaveStateSlot", "Keyboard/Shift & Keyboard/F2" },
			{ "ToggleFrameLimit", "Keyboard/Shift & Keyboard/F4" },
			{ "ToggleTurbo", "Keyboard/Tab" },
			{ "Screenshot", "Keyboard/F8" },
		};

		const char* controlName(PadControl control)
		{
			switch (control)
			{
			case PadControl::South:
				return "FaceSouth";
			case PadControl::East:
				return "FaceEast";
			case PadControl::West:
				return "FaceWest";
			case PadControl::North:
				return "FaceNorth";
			case PadControl::Back:
				return "Back";
			case PadControl::Guide:
				return "Guide";
			case PadControl::Start:
				return "Start";
			case PadControl::LeftStick:
				return "LeftStick";
			case PadControl::RightStick:
				return "RightStick";
			case PadControl::LeftShoulder:
				return "LeftShoulder";
			case PadControl::RightShoulder:
				return "RightShoulder";
			case PadControl::DPadUp:
				return "DPadUp";
			case PadControl::DPadDown:
				return "DPadDown";
			case PadControl::DPadLeft:
				return "DPadLeft";
			case PadControl::DPadRight:
				return "DPadRight";
			case PadControl::LeftTrigger:
				return "+LeftTrigger";
			case PadControl::RightTrigger:
				return "+RightTrigger";
			}
			return "Guide";
		}

		// PCSX2 has no rewind
		const char* hotkeyName(util::HotkeyAction action)
		{
			using util::HotkeyAction;
			switch (action)
			{
			case HotkeyAction::Exit:
				return "ShutdownVM";
			case HotkeyAction::Menu:
				return "OpenPauseMenu";
			case HotkeyAction::Reset:
				return "ResetVM";
			case HotkeyAction::LoadState:
				return "LoadStateFromSlot";
			case HotkeyAction::SaveState:
				return "SaveStateToSlot";
			case HotkeyAction::NextSlot:
				return "NextSaveStateSlot";
			case HotkeyAction::PreviousSlot:
				return "PreviousSaveStateSlot";
			case HotkeyAction::FastForward:
				return "HoldTurbo";
			case HotkeyAction::Screenshot:
				return "Screenshot";
			case HotkeyAction::Rewind:
				return nullptr;
			}
			return nullptr;
		}

		const char* boolString(bool value)
		{
			return value ? "true" : "false";
		}
	}   // namespace

	void Pcsx2Generator::writeControllers(const LaunchContext& ctx, IniFile& ini)
	{
		ini.set("InputSources", "Keyboard", "true");
		ini.set("InputSources", "Mouse", "true");
		ini.set("InputSources", "SDL", "true");

		// a multitap on port 1 for 4 players, on both ports for 8, when the option asks for it
		int pads = static_cast<int>(ctx.controllers.size());
		std::string multitap = ctx.settings.getString("pcsx2_multitap");
		int slots = 2;
		if (multitap == "4" && pads > 2)
			slots = 4;
		else if (multitap == "8" && pads > 2)
			slots = pads > 4 ? 8 : 4;
		ini.set("Pad", "MultitapPort1", boolString(slots >= 4));
		ini.set("Pad", "MultitapPort2", boolString(slots == 8));

		for (int i = 1; i <= 8; ++i)
			ini.removeSection("Pad" + std::to_string(i));

		bool sony = false;
		int player = 0;
		for (const Controller& pad : ctx.controllers)
		{
			if (++player > slots)
				break;

			// with a multitap on port 1 only, its slots are pads 1, 3, 4 and 5: pad 2 is port 2
			int index = (slots == 4 && player > 1) ? player + 1 : player;
			std::string section = "Pad" + std::to_string(index);
			std::string sdl = "SDL-" + std::to_string(pad.deviceIndex) + "/";

			for (const auto& [option, value] : padOptions)
				ini.set(section, option, value);
			for (const auto& [option, binding] : padBindings)
				ini.set(section, option, sdl + binding);

			sony = sony || std::ranges::find(sonyGuids, util::guidWithoutCrc(pad.guid)) != std::end(sonyGuids);
		}
		ini.set("InputSources", "SDLControllerEnhancedMode", boolString(sony));

		// [Hotkeys]: the hotkey of player 1 held with another control; the keyboard without a pad
		ini.removeSection("Hotkeys");
		if (const Controller* pad = util::firstPlayer(ctx))
		{
			std::string sdl = "SDL-" + std::to_string(pad->deviceIndex) + "/";
			std::string hotkey = sdl + controlName(util::hotkeyControl(*pad));
			for (const auto& [action, control] : util::hotkeys)
			{
				if (const char* name = hotkeyName(action))
				{
					std::string chord = hotkey;
					chord += " & ";
					chord += sdl;
					chord += controlName(control);
					ini.set("Hotkeys", name, chord);
				}
			}
		}
		else
		{
			for (const auto& [name, key] : keyboardHotkeys)
				ini.set("Hotkeys", name, key);
		}
	}
}   // namespace es::launcher::reference
