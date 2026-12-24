// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_mupen64plus), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/mupen64plus_pads.rs replaced.
#include "reference/Mupen64PlusInput.h"

#include "reference/Mupen64PlusGenerator.h"
#include "util/Gamepad.h"
#include "util/IniFile.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <map>
#include <string>
#include <string_view>

namespace es::launcher::reference
{
	namespace
	{
		using Layout = std::map<std::string, std::string, std::less<>>;

		// batocera-launch's input.xml: ES input -> N64 control, for any pad...
		const Layout& defaultLayout()
		{
			static const Layout layout = {
				{ "l3", "Mempak switch" },
				{ "r3", "Rumblepak switch" },
				{ "a", "C Button R" },
				{ "b", "A Button" },
				{ "x", "C Button U" },
				{ "y", "B Button" },
				{ "start", "Start" },
				{ "pageup", "L Trig" },
				{ "pagedown", "R Trig" },
				{ "l2", "Z Trig" },
				{ "up", "DPad U" },
				{ "down", "DPad D" },
				{ "right", "DPad R" },
				{ "left", "DPad L" },
				{ "joystick1up", "Y Axis" },
				{ "joystick1down", "Y Axis" },
				{ "joystick1left", "X Axis" },
				{ "joystick1right", "X Axis" },
				{ "joystick2up", "C Button U" },
				{ "joystick2down", "C Button D" },
				{ "joystick2left", "C Button L" },
				{ "joystick2right", "C Button R" },
			};
			return layout;
		}

		// ... and for Nintendo 64 pads, or when the player picked the N64 layout
		const Layout& n64Layout()
		{
			static const Layout layout = {
				{ "l3", "Mempak switch" },
				{ "r3", "Rumblepak switch" },
				{ "a", "B Button" },
				{ "b", "A Button" },
				{ "x", "C Button U" },
				{ "y", "C Button L" },
				{ "start", "Start" },
				{ "select", "Z Trig" },
				{ "pageup", "L Trig" },
				{ "pagedown", "R Trig" },
				{ "l2", "C Button D" },
				{ "r2", "C Button R" },
				{ "up", "DPad U" },
				{ "down", "DPad D" },
				{ "right", "DPad R" },
				{ "left", "DPad L" },
				{ "joystick1up", "Y Axis" },
				{ "joystick1down", "Y Axis" },
				{ "joystick1left", "X Axis" },
				{ "joystick1right", "X Axis" },
			};
			return layout;
		}

		// Every control of [Input-SDL-ControlN], cleared before binding
		constexpr std::array controls = {
			"Mempak switch",
			"Rumblepak switch",
			"A Button",
			"B Button",
			"Start",
			"L Trig",
			"R Trig",
			"Z Trig",
			"DPad U",
			"DPad D",
			"DPad R",
			"DPad L",
			"X Axis",
			"Y Axis",
			"C Button U",
			"C Button D",
			"C Button L",
			"C Button R",
		};

		// An N64 pad is recognized by its GUID and its name together: several adapters
		// share the same GUID, and the name is what tells the real N64-shaped pad from a
		// generic one, whose layout would put the A and B buttons in the wrong places.
		bool isN64Pad(const Controller& pad)
		{
			static constexpr std::array guids = {
				"050000007e0500001920000001800000",
				"05000000c82d00006928000000010000",
				"030000007e0500001920000011810000",
				"05000000c82d00001930000001000000",
				"03000000c82d00001930000011010000",
			};
			static constexpr std::array names = {
				"N64 Controller",
				"Nintendo Co., Ltd. N64 Controller",
				"8BitDo N64 Modkit",
				"8BitDo 64 BT",
				"8BitDo 8BitDo 64 Bluetooth Controller",
			};
			return std::ranges::find(guids, pad.guid) != guids.end() && std::ranges::find(names, pad.name) != names.end();
		}

		// SDL hat values are bit flags, one per direction; ES stores them unchanged. The
		// opposite direction is needed because Mupen64Plus binds a hat axis with both ends
		// on the first direction it sees.
		const char* hatDirection(int value)
		{
			switch (value)
			{
			case 1:
				return "Up";
			case 2:
				return "Right";
			case 4:
				return "Down";
			case 8:
				return "Left";
			default:
				return nullptr;
			}
		}

		const char* hatOpposite(int value)
		{
			switch (value)
			{
			case 1:
				return "Down";
			case 2:
				return "Left";
			case 4:
				return "Up";
			case 8:
				return "Right";
			default:
				return nullptr;
			}
		}

		double settingDouble(const Settings& s, std::string_view key, double fallback)
		{
			auto value = s.get(key);
			if (!value)
				return fallback;
			try
			{
				return std::stod(*value);
			}
			catch (const std::exception&)
			{
				return fallback;
			}
		}

		constexpr int analogPeak = 32768;

		// per player options, players 1 to 4
		constexpr std::array controllerOptions = { "mupen64-controller1", "mupen64-controller2", "mupen64-controller3", "mupen64-controller4" };
		constexpr std::array sensitivityOptions = { "mupen64-sensitivity1", "mupen64-sensitivity2", "mupen64-sensitivity3", "mupen64-sensitivity4" };
		constexpr std::array deadzoneOptions = { "mupen64-deadzone1", "mupen64-deadzone2", "mupen64-deadzone3", "mupen64-deadzone4" };

		const char* playerOption(const std::array<const char*, 4>& options, int player)
		{
			return player >= 1 && player <= 4 ? options[player - 1] : "";
		}

		// The analog range is -32768..32767, and Mupen64Plus wants the peak as a positive
		// number for each axis. A higher peak lowers the sensitivity, so the multiplier is
		// mirrored around the default: 1.0 gives the full range, 1.5 a smaller one.
		std::string peak(const Settings& s, int player)
		{
			double multiplier = settingDouble(s, playerOption(sensitivityOptions, player), 1.0);
			double adjusted = analogPeak * multiplier;
			long value = std::lround(analogPeak - (adjusted - analogPeak));
			return std::to_string(value) + "," + std::to_string(value);
		}

		std::string deadzone(const Settings& s, int player)
		{
			long value = std::lround(analogPeak * settingDouble(s, playerOption(deadzoneOptions, player), 0.01));
			return std::to_string(value) + "," + std::to_string(value);
		}

		// Mupen64Plus's binding of one ES input to one N64 control, empty when it is
		// skipped. The syntax is the core's own: "button(n)", "hat(n direction)" and
		// "axis(n+)" name the SDL device the pad was given, not its evdev code. A stick
		// bound to a button needs both directions on the first one, since the core stores
		// a range per axis; an axis bound to a stick control does the same in reverse.
		std::string binding(const Controller& pad, const std::string& name, const InputBinding& input, const std::string& control)
		{
			bool axisControl = control == "X Axis" || control == "Y Axis";
			std::string id = std::to_string(input.id);

			switch (input.type)
			{
			case InputBinding::Type::Button:
			{
				if (!axisControl)
					return "button(" + id + ")";

				// a button on a stick axis: bind both directions on the first one
				const char* reverse = name == "up" || name == "joystick1up" ? "down" : name == "left" || name == "joystick1left" ? "right"
				                                                                                                                 : nullptr;
				if (reverse == nullptr)
					return {};
				const InputBinding* other = pad.find(name.starts_with("joystick1") ? std::string("joystick1") + reverse : reverse);
				if (other != nullptr && other->type == InputBinding::Type::Button)
					return "button(" + id + ", " + std::to_string(other->id) + ")";
				return "button(" + id + ")";
			}
			case InputBinding::Type::Hat:
			{
				const char* direction = hatDirection(input.value);
				if (direction == nullptr)
					return {};
				if (!axisControl)
					return "hat(" + id + " " + direction + ")";
				// both directions on the first one (up, left)
				if (input.value == 1 || input.value == 8)
					return "hat(" + id + " " + direction + " " + hatOpposite(input.value) + ")";
				return {};
			}
			case InputBinding::Type::Axis:
			{
				bool negative = input.value < 0;
				if (axisControl)
				{
					// ES records up and left: both directions from the one input
					if (name != "up" && name != "left" && !name.ends_with("up") && !name.ends_with("left"))
						return {};
					return negative ? "axis(" + id + "-," + id + "+)" : "axis(" + id + "+," + id + "-)";
				}
				return "axis(" + id + (negative ? "-)" : "+)");
			}
			case InputBinding::Type::Key:
				break;
			}
			return {};
		}
	}   // namespace

	// Bind one pad to the N64 controls. The layout depends on the pad: an N64-shaped one,
	// or a player who chose the N64 layout, gets the layout where A and B match the
	// original pad. Two fallbacks keep games playable on missing inputs: Z moves to L1
	// when there is no left trigger, and the d-pad drives the stick when the pad has no
	// left stick. ES records only the up/left direction of a stick, so the right stick's
	// other directions are added with the opposite sign before binding.
	std::map<std::string, std::string> Mupen64PlusGenerator::padBindings(const LaunchContext& ctx, const Controller& pad)
	{
		bool n64 = isN64Pad(pad) || ctx.settings.getString(playerOption(controllerOptions, pad.player), "retropad") != "retropad";
		Layout layout = n64 ? n64Layout() : defaultLayout();

		// Z matters: without a left trigger, put it on L1
		if (pad.find("l2") == nullptr)
			layout["pageup"] = layout["l2"];

		// no left stick: the d-pad drives the stick, which more games use
		if (pad.find("joystick1up") == nullptr)
		{
			layout["up"] = layout["joystick1up"];
			layout["down"] = layout["joystick1down"];
			layout["left"] = layout["joystick1left"];
			layout["right"] = layout["joystick1right"];
		}

		// ES records one direction per stick: the right stick's other directions are the opposite sign
		std::map<std::string, InputBinding, std::less<>> inputs(pad.inputs.begin(), pad.inputs.end());
		for (auto [stick, opposite] : { std::pair{ "joystick2up", "joystick2down" }, std::pair{ "joystick2left", "joystick2right" } })
		{
			auto it = inputs.find(stick);
			if (it != inputs.end() && it->second.type == InputBinding::Type::Axis && !inputs.contains(opposite))
			{
				InputBinding reversed = it->second;
				reversed.value = -reversed.value;
				inputs[opposite] = reversed;
			}
		}

		std::map<std::string, std::string> result;
		for (const auto& [name, input] : inputs)
		{
			auto it = layout.find(name);
			if (it == layout.end() || it->second.empty())
				continue;

			std::string value = binding(pad, name, input, it->second);
			if (value.empty())
				continue;

			std::string& slot = result[it->second];
			if (!slot.empty())
				slot += ' ';
			slot += value;
		}
		return result;
	}

	// Write the four controller sections. Mupen64Plus has four ports; the controllers ES
	// knows fill them in player order, and a port without a player is written as
	// unplugged, which stops the core from keeping a stale binding from a previous
	// launch. The pad name is reduced to ASCII because the ini parser the core uses
	// cannot read UTF-8 reliably in that field.
	void writeControllers(const LaunchContext& ctx, util::IniFile& ini)
	{
		// pads, in player order; the other ports unplugged
		int port = 0;
		for (const Controller& pad : ctx.controllers)
		{
			if (++port > 4)
				break;

			std::string section = "Input-SDL-Control" + std::to_string(port);
			ini.set(section, "Version", "2");
			ini.set(section, "mode", "0");   // fully manual
			ini.set(section, "device", std::max(pad.deviceIndex, 0));
			std::string name;
			std::ranges::copy_if(pad.name, std::back_inserter(name), [](char c)
			    { return static_cast<unsigned char>(c) < 0x80; });
			ini.set(section, "name", "\"" + name + "\"");
			ini.set(section, "plugged", "True");
			ini.set(section, "plugin", "2");   // memory pak
			ini.set(section, "mouse", "False");
			ini.set(section, "AnalogDeadzone", deadzone(ctx.settings, pad.player));
			ini.set(section, "AnalogPeak", peak(ctx.settings, pad.player));

			auto bindings = Mupen64PlusGenerator::padBindings(ctx, pad);
			for (const char* control : controls)
			{
				auto it = bindings.find(control);
				ini.set(section, control, it == bindings.end() ? "" : "\"" + it->second + "\"");
			}
		}
		for (++port; port <= 4; ++port)
		{
			std::string section = "Input-SDL-Control" + std::to_string(port);
			ini.set(section, "Version", "2");
			ini.set(section, "plugged", "False");
		}
	}
}   // namespace es::launcher::reference
