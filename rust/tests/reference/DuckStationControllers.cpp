// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch.emulators.duckstation), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/duckstation_pads.rs replaced.
#include "reference/DuckStationGenerator.h"

#include "util/Gamepad.h"
#include "util/IniFile.h"

#include <string>
#include <string_view>
#include <utility>

namespace es::launcher::reference
{
	using util::IniFile;
	using util::PadControl;

	namespace
	{
		// PlayStation pad control -> SDL gamepad control, as DuckStation names it
		constexpr std::pair<const char*, const char*> padBindings[] = {
			{ "Up", "DPadUp" },
			{ "Right", "DPadRight" },
			{ "Down", "DPadDown" },
			{ "Left", "DPadLeft" },
			{ "Triangle", "Y" },
			{ "Circle", "B" },
			{ "Cross", "A" },
			{ "Square", "X" },
			{ "Select", "Back" },
			{ "Start", "Start" },
			{ "L1", "LeftShoulder" },
			{ "R1", "RightShoulder" },
			{ "L2", "+LeftTrigger" },
			{ "R2", "+RightTrigger" },
			{ "L3", "LeftStick" },
			{ "R3", "RightStick" },
			{ "LLeft", "-LeftX" },
			{ "LRight", "+LeftX" },
			{ "LDown", "+LeftY" },
			{ "LUp", "-LeftY" },
			{ "RLeft", "-RightX" },
			{ "RRight", "+RightX" },
			{ "RDown", "+RightY" },
			{ "RUp", "-RightY" },
			{ "SmallMotor", "SmallMotor" },
			{ "LargeMotor", "LargeMotor" },
		};

		constexpr std::pair<const char*, const char*> negconBindings[] = {
			{ "A", "B" },
			{ "B", "Y" },
			{ "I", "+RightTrigger" },
			{ "II", "+LeftTrigger" },
			{ "L", "LeftShoulder" },
			{ "R", "RightShoulder" },
			{ "SteeringLeft", "-LeftX" },
			{ "SteeringRight", "+LeftX" },
		};

		// Without a pad, the keyboard keys batocera-launch uses
		constexpr std::pair<const char*, const char*> keyboardHotkeys[] = {
			{ "FastForward", "Keyboard/Tab" },
			{ "Reset", "Keyboard/F6" },
			{ "LoadSelectedSaveState", "Keyboard/F1" },
			{ "SaveSelectedSaveState", "Keyboard/F2" },
			{ "SelectPreviousSaveStateSlot", "Keyboard/F3" },
			{ "SelectNextSaveStateSlot", "Keyboard/F4" },
			{ "Screenshot", "Keyboard/F10" },
			{ "Rewind", "Keyboard/F5" },
			{ "OpenPauseMenu", "Keyboard/F7" },
			{ "ChangeDisc", "Keyboard/F8" },
			{ "PowerOff", "Keyboard/Escape" },
		};

		const char* controlName(PadControl control)
		{
			switch (control)
			{
			case PadControl::South:
				return "A";
			case PadControl::East:
				return "B";
			case PadControl::West:
				return "X";
			case PadControl::North:
				return "Y";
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

		const char* hotkeyName(util::HotkeyAction action)
		{
			using util::HotkeyAction;
			switch (action)
			{
			case HotkeyAction::Exit:
				return "PowerOff";
			case HotkeyAction::Menu:
				return "OpenPauseMenu";
			case HotkeyAction::Reset:
				return "Reset";
			case HotkeyAction::LoadState:
				return "LoadSelectedSaveState";
			case HotkeyAction::SaveState:
				return "SaveSelectedSaveState";
			case HotkeyAction::NextSlot:
				return "SelectNextSaveStateSlot";
			case HotkeyAction::PreviousSlot:
				return "SelectPreviousSaveStateSlot";
			case HotkeyAction::Rewind:
				return "Rewind";
			case HotkeyAction::FastForward:
				return "FastForward";
			case HotkeyAction::Screenshot:
				return "Screenshot";
			}
			return "";
		}
	}   // namespace

	void DuckStationGenerator::writeControllers(const LaunchContext& ctx, IniFile& ini)
	{
		const Settings& s = ctx.settings;

		// The features are per controller; the keys are spelled out so build_es_features.py finds them.
		constexpr std::string_view controllerKeys[] = { "duckstation_Controller1", "duckstation_Controller2" };

		for (int player = 1; player <= 8; ++player)
		{
			std::string section = "Pad" + std::to_string(player);
			ini.removeSection(section);
			ini.set(section, "Type", "None");
		}

		ini.set("ControllerPorts", "ControllerSettingsMigrated", "true");
		ini.set("ControllerPorts", "MultitapMode", "Disabled");
		ini.set("ControllerPorts", "PointerXScale", "8");
		ini.set("ControllerPorts", "PointerYScale", "8");
		ini.set("ControllerPorts", "PointerXInvert", "false");
		ini.set("ControllerPorts", "PointerYInvert", "false");

		int player = 0;
		for (const Controller& pad : ctx.controllers)
		{
			if (++player > 8)
				break;

			// a multitap for players 3 and more
			if (player > 2)
				ini.set("ControllerPorts", "MultitapMode", player > 4 ? "BothPorts" : "Port1Only");

			std::string section = "Pad" + std::to_string(player);
			std::string sdl = "SDL-" + std::to_string(pad.deviceIndex);
			std::string type = player <= 2 ? s.getString(controllerKeys[player - 1], "DigitalController") : "DigitalController";
			ini.set(section, "Type", type);

			for (const auto& [option, binding] : padBindings)
				ini.set(section, option, sdl + "/" + binding);
			ini.set(section, "VibrationBias", "8");

			std::string digitalMode = s.getString("duckstation_digitalmode", "false");
			ini.set(section, "AnalogDPadInDigitalMode", digitalMode);
			if (digitalMode != "false" && type == "AnalogController")
				ini.set(section, "Analog", sdl + "/Guide");

			if (type == "NeGcon" || type == "NeGconRumble")
				for (const auto& [option, binding] : negconBindings)
					ini.set(section, option, sdl + "/" + binding);

			if (type == "PlayStationMouse")
			{
				ini.set(section, "Right", sdl + "/B");
				ini.set(section, "Left", sdl + "/A");
			}
		}

		// [Hotkeys]: the hotkey of player 1 held with another control; the keyboard without a pad
		ini.removeSection("Hotkeys");
		if (const Controller* pad = util::firstPlayer(ctx))
		{
			std::string sdl = "SDL-" + std::to_string(pad->deviceIndex) + "/";
			std::string hotkey = sdl + controlName(util::hotkeyControl(*pad));
			for (const auto& [action, control] : util::hotkeys)
			{
				std::string chord = hotkey;
				chord += " & ";
				chord += sdl;
				chord += controlName(control);
				ini.set("Hotkeys", hotkeyName(action), chord);
			}
		}
		else
		{
			for (const auto& [name, key] : keyboardHotkeys)
				ini.set("Hotkeys", name, key);
		}
	}
}   // namespace es::launcher::reference
