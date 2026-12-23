// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-rpcs3, Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/rpcs3_pads.rs replaced.
#include "reference/Rpcs3Generator.h"

#include "util/Gamepad.h"
#include "util/YamlFile.h"

#include <algorithm>
#include <map>
#include <string>
#include <string_view>

namespace es::launcher::reference
{
	using util::YamlFile;

	namespace
	{
		// Sony pads RPCS3 drives through its own handlers (rpcs3_controllerN = Sony): GUID -> handler, device
		struct SonyPad
		{
			std::string_view guid;
			std::string_view handler;
			std::string_view device;
		};
		constexpr SonyPad sonyPads[] = {
			{ "030000004c0500006802000011010000", "DualShock 3", "DS3 Pad" },
			{ "030000004c0500006802000011810000", "DualShock 3", "DS3 Pad" },
			{ "050000004c0500006802000000800000", "DualShock 3", "DS3 Pad" },
			{ "050000004c0500006802000000000000", "DualShock 3", "DS3 Pad" },
			{ "030000004c050000c405000011810000", "DualShock 4", "DS4 Pad" },
			{ "050000004c050000c405000000810000", "DualShock 4", "DS4 Pad" },
			{ "030000004c050000cc09000011010000", "DualShock 4", "DS4 Pad" },
			{ "050000004c050000cc09000000010000", "DualShock 4", "DS4 Pad" },
			{ "030000004c050000cc09000011810000", "DualShock 4", "DS4 Pad" },
			{ "050000004c050000cc09000000810000", "DualShock 4", "DS4 Pad" },
			{ "030000004c050000a00b000011010000", "DualShock 4", "DS4 Pad" },
			{ "030000004c050000a00b000011810000", "DualShock 4", "DS4 Pad" },
			{ "030000004c050000e60c000011810000", "DualSense", "DualSense Pad" },
			{ "050000004c050000e60c000000810000", "DualSense", "DualSense Pad" },
		};

		// The PS3 buttons on an SDL gamepad: SDL_GAMECONTROLLERCONFIG gives ES's mapping, so
		// these names are the same for every pad
		constexpr std::pair<const char*, const char*> sdlButtons[] = {
			{ "Left Stick Left", "LS X-" },
			{ "Left Stick Down", "LS Y-" },
			{ "Left Stick Right", "LS X+" },
			{ "Left Stick Up", "LS Y+" },
			{ "Right Stick Left", "RS X-" },
			{ "Right Stick Down", "RS Y-" },
			{ "Right Stick Right", "RS X+" },
			{ "Right Stick Up", "RS Y+" },
			{ "Start", "Start" },
			{ "Select", "Back" },
			{ "PS Button", "Guide" },
			{ "Square", "West" },
			{ "Cross", "South" },
			{ "Circle", "East" },
			{ "Triangle", "North" },
			{ "Left", "Left" },
			{ "Down", "Down" },
			{ "Right", "Right" },
			{ "Up", "Up" },
			{ "R1", "RB" },
			{ "R2", "RT" },
			{ "R3", "RS" },
			{ "L1", "LB" },
			{ "L2", "LT" },
			{ "L3", "LS" },
		};

		constexpr std::pair<const char*, const char*> sonyButtons[] = {
			{ "Left Stick Left", "LS X-" },
			{ "Left Stick Down", "LS Y-" },
			{ "Left Stick Right", "LS X+" },
			{ "Left Stick Up", "LS Y+" },
			{ "Right Stick Left", "RS X-" },
			{ "Right Stick Down", "RS Y-" },
			{ "Right Stick Right", "RS X+" },
			{ "Right Stick Up", "RS Y+" },
			{ "Start", "Options" },
			{ "Select", "Share" },
			{ "PS Button", "PS Button" },
			{ "Square", "Square" },
			{ "Cross", "Cross" },
			{ "Circle", "Circle" },
			{ "Triangle", "Triangle" },
			{ "Left", "Left" },
			{ "Down", "Down" },
			{ "Right", "Right" },
			{ "Up", "Up" },
			{ "R1", "R1" },
			{ "R2", "R2" },
			{ "R3", "R3" },
			{ "L1", "L1" },
			{ "L2", "L2" },
			{ "L3", "L3" },
		};

		const SonyPad* sonyPad(std::string_view guid)
		{
			std::string withoutCrc = util::guidWithoutCrc(guid);
			for (const SonyPad& pad : sonyPads)
				if (pad.guid == withoutCrc)
					return &pad;
			return nullptr;
		}

		void setMotionSensors(YamlFile& yaml, std::string_view player, bool sdl)
		{
			constexpr std::pair<const char*, const char*> sensors[] = {
				{ "Motion Sensor X", "X" }, { "Motion Sensor Y", "Y" }, { "Motion Sensor Z", "Z" }, { "Motion Sensor G", "RY" }
			};
			for (const auto& [sensor, axis] : sensors)
			{
				yaml.set({ player, "Config", sensor, "Axis" }, sdl ? axis : "");
				yaml.set({ player, "Config", sensor, "Mirrored" }, false);
				yaml.set({ player, "Config", sensor, "Shift" }, 0);
			}
		}

		// The values RPCS3 writes for a pad, after the buttons
		void setPadTuning(YamlFile& yaml, std::string_view player, bool sdl, bool rumble)
		{
			auto set = [&](const char* key, auto value)
			{ yaml.set({ player, "Config", key }, value); };

			set("Pressure Intensity Button", "");
			set("Pressure Intensity Percent", 50);
			set("Pressure Intensity Toggle Mode", false);
			if (sdl)
			{
				set("Pressure Intensity Deadzone", 0);
				set("Analog Limiter Button", "");
				set("Analog Limiter Toggle Mode", false);
			}
			set("Left Stick Multiplier", 100);
			set("Right Stick Multiplier", 100);
			set("Left Stick Deadzone", sdl ? 8000 : 40);
			set("Right Stick Deadzone", sdl ? 8000 : 40);
			if (sdl)
			{
				set("Left Stick Anti-Deadzone", 4259);
				set("Right Stick Anti-Deadzone", 4259);
			}
			set("Left Trigger Threshold", 0);
			set("Right Trigger Threshold", 0);
			set("Left Pad Squircling Factor", 8000);
			set("Right Pad Squircling Factor", 8000);
			set("Color Value R", 0);
			set("Color Value G", 0);
			set("Color Value B", 20);
			set("Blink LED when battery is below 20%", true);
			set("Use LED as a battery indicator", false);
			set("LED battery indicator brightness", 10);
			set("Player LED enabled", true);
			set("Large Vibration Motor Multiplier", rumble ? 100 : 0);
			set("Small Vibration Motor Multiplier", rumble ? 100 : 0);
			set("Switch Vibration Motors", false);
			set("Mouse Movement Mode", "Relative");
			set("Mouse Deadzone X Axis", 60);
			set("Mouse Deadzone Y Axis", 60);
			set("Mouse Acceleration X Axis", 200);
			set("Mouse Acceleration Y Axis", 250);
			set("Left Stick Lerp Factor", 100);
			set("Right Stick Lerp Factor", 100);
			set("Analog Button Lerp Factor", 100);
			set("Trigger Lerp Factor", 100);
			set("Device Class Type", 0);
			set("Vendor ID", 1356);
			set("Product ID", 616);
		}
	}   // namespace

	YamlFile Rpcs3Generator::inputConfig(const LaunchContext& ctx)
	{
		const Settings& s = ctx.settings;
		YamlFile yaml;

		// The features are per controller; the keys are spelled out so build_es_features.py finds them.
		constexpr std::string_view controllerKeys[] = {
			"rpcs3_controller1",
			"rpcs3_controller2",
			"rpcs3_controller3",
			"rpcs3_controller4",
			"rpcs3_controller5",
			"rpcs3_controller6",
			"rpcs3_controller7",
		};
		constexpr std::string_view rumbleKeys[] = {
			"rpcs3_rumble1",
			"rpcs3_rumble2",
			"rpcs3_rumble3",
			"rpcs3_rumble4",
			"rpcs3_rumble5",
			"rpcs3_rumble6",
			"rpcs3_rumble7",
		};

		// RPCS3 numbers the devices of the same name: "Xbox Controller 1", "Xbox Controller 2"
		std::map<std::string, int> counts;

		for (size_t i = 0; i < ctx.controllers.size() && i < 7; ++i)
		{
			const Controller& pad = ctx.controllers[i];
			std::string n = std::to_string(i + 1);
			std::string player = "Player " + n + " Input";
			bool rumble = s.getBool(rumbleKeys[i], true);

			const SonyPad* sony = sonyPad(pad.guid);
			if (sony != nullptr && s.getString(controllerKeys[i]) == "Sony")
			{
				int count = ++counts[std::string(sony->device)];
				yaml.set({ player, "Handler" }, sony->handler);
				yaml.set({ player, "Device" }, std::string(sony->device) + " #" + std::to_string(count));
				for (const auto& [button, control] : sonyButtons)
					yaml.set({ player, "Config", button }, control);
				setMotionSensors(yaml, player, false);
				setPadTuning(yaml, player, false, rumble);
			}
			else
			{
				// SDL names the pad as ES's mapping does, commas included: RPCS3 cannot have them
				std::string name = pad.name;
				std::ranges::replace(name, ',', '.');
				int count = ++counts[name];
				yaml.set({ player, "Handler" }, "SDL");
				yaml.set({ player, "Device" }, name + " " + std::to_string(count));
				for (const auto& [button, control] : sdlButtons)
					yaml.set({ player, "Config", button }, control);
				for (const char* unused : { "IR Nose", "IR Tail", "IR Left", "IR Right", "Tilt Left", "Tilt Right" })
					yaml.set({ player, "Config", unused }, "");
				setMotionSensors(yaml, player, true);
				yaml.set({ player, "Config", "Orientation Reset Button" }, "");
				yaml.set({ player, "Config", "Orientation Enabled" }, false);
				setPadTuning(yaml, player, true, rumble);
			}
			yaml.set({ player, "Buddy Device" }, "");
		}

		return yaml;
	}
}   // namespace es::launcher::reference
