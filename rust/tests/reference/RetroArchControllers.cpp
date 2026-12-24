// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch (batocera_launch_libretro.emulator), Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/retroarch_pads.rs replaced.
#include "reference/RetroArchGenerator.h"

#include "es-launcher/EvdevLayout.h"
#include "reference/Cores.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace es::launcher::reference::retroarch
{
	namespace
	{
		// ES input -> RetroArch hotkey, pressed together with the hotkey button of player 1.
		// The hotkey is bound through input_enable_hotkey_btn, so these names only have to
		// match the action RetroArch expects; the same list is cleared before binding, or
		// a removed binding would survive from the previous launch.
		constexpr std::pair<const char*, const char*> hotkeys[] = {
			{ "start", "exit_emulator" },
			{ "b", "menu_toggle" },
			{ "a", "reset" },
			{ "x", "load_state" },
			{ "y", "save_state" },
			{ "up", "state_slot_increase" },
			{ "down", "state_slot_decrease" },
			{ "left", "rewind" },
			{ "right", "hold_fast_forward" },
			{ "pageup", "screenshot" },
			{ "pagedown", "ai_service" },
			{ "l2", "shader_prev" },
			{ "r2", "shader_next" },
		};

		// ES joystick input -> RetroArch analog stick axis
		constexpr std::pair<const char*, const char*> sticks[] = {
			{ "joystick1up", "l_y" },
			{ "joystick1left", "l_x" },
			{ "joystick2up", "r_y" },
			{ "joystick2left", "r_x" },
		};

		const char* typeSuffix(const InputBinding& input)
		{
			return input.type == InputBinding::Type::Axis ? "axis" : "btn";
		}

		// The value RetroArch expects for a pad input: a button number, a signed axis
		// number or a hat direction. Keyboard keys give nothing, because their SDL codes
		// mean nothing to RetroArch; the key keeps whatever the player set in its menu.
		// The suffix that follows the key (_btn or _axis) is chosen by typeSuffix.
		std::optional<std::string> inputValue(const InputBinding& input)
		{
			switch (input.type)
			{
			case InputBinding::Type::Button:
				return std::to_string(input.id);
			case InputBinding::Type::Axis:
				return (input.value < 0 ? "-" : "+") + std::to_string(input.id);
			case InputBinding::Type::Hat:
				switch (input.value)
				{
				case 1:
					return "h" + std::to_string(input.id) + "up";
				case 2:
					return "h" + std::to_string(input.id) + "right";
				case 4:
					return "h" + std::to_string(input.id) + "down";
				case 8:
					return "h" + std::to_string(input.id) + "left";
				default:
					return std::nullopt;
				}
			default:
				return std::nullopt;
			}
		}
	}   // namespace

	// Bind the pads from the ES mapping. RetroArch's default autoconfiguration is off
	// because ES already knows every button, but pads can be numbered differently by
	// RetroArch's udev driver, so the evdev layout translates the bindings first. The
	// fightstick layout swaps the shoulders for arcade sticks, and the core may adjust
	// single buttons for its own pad type. Hotkeys belong to player 1's pad.
	void RetroArchGenerator::setControllers(const LaunchContext& ctx, ConfigFile& config)
	{
		const Core& core = coreProfile(ctx.core);

		// The player binds the pads in RetroArch's own menu (or its autoconfig profiles): leave them alone
		if (ctx.settings.getBool("disableautocontrollers", false))
		{
			config.set("input_autodetect_enable", true);
			return;
		}

		// Forget the pads of the previous launch; RetroArch keeps its keyboard defaults
		config.removeStartingWith("input_player");
		config.removeStartingWith("input_libretro_device_p");
		config.remove("input_enable_hotkey_btn");
		config.remove("input_enable_hotkey_axis");
		for (const auto& [es, action] : hotkeys)
		{
			config.remove(std::string("input_") + action + "_btn");
			config.remove(std::string("input_") + action + "_axis");
		}

		// ES numbers the controls as SDL3 does; RetroArch's udev driver numbers them its own way
		// (see EvdevLayout): read the pad's evdev device to give RetroArch its numbers
		std::string joypadDriver = ctx.settings.getString("input_joypad_driver", "udev");
		std::vector<Controller> pads;
		for (const Controller& pad : ctx.controllers)
		{
			auto layout = joypadDriver == "udev" ? EvdevLayout::read(pad.devicePath) : std::nullopt;
			pads.push_back(layout ? layout->sdlToUdev(pad) : pad);
		}

		config.set("input_joypad_driver", joypadDriver);
		config.set("input_max_users", 16);
		config.set("input_autodetect_enable", false);   // ES already knows the mappings

		bool fightstick = ctx.settings.getString("altlayout") == "fightstick";

		for (const Controller& pad : pads)
		{
			std::string player = "input_player" + std::to_string(pad.player) + "_";

			ButtonMap buttons = {
				{ "a", "a" },
				{ "b", "b" },
				{ "x", "x" },
				{ "y", "y" },
				{ "pageup", "l" },
				{ "pagedown", "r" },
				{ "l2", "l2" },
				{ "r2", "r2" },
				{ "l3", "l3" },
				{ "r3", "r3" },
				{ "start", "start" },
				{ "select", "select" },
			};

			// X Y L1 L2 / A B R1 R2  ->  X Y R1 L1 / A B R2 L2
			if (fightstick)
			{
				for (auto& [es, ra] : buttons)
				{
					if (es == "pageup")
						ra = "l2";
					else if (es == "pagedown")
						ra = "l";
					else if (es == "l2")
						ra = "r2";
					else if (es == "r2")
						ra = "r";
				}
			}

			core.adjustButtons(ctx, pad, buttons);

			for (const auto& [es, ra] : buttons)
			{
				const InputBinding* input = pad.find(es);
				if (input == nullptr)
					continue;
				if (auto value = inputValue(*input))
					config.set(player + ra + "_" + typeSuffix(*input), *value);
			}

			for (const char* direction : { "up", "down", "left", "right" })
			{
				const InputBinding* input = pad.find(direction);
				if (input == nullptr)
					continue;
				if (auto value = inputValue(*input))
					config.set(player + direction + "_" + typeSuffix(*input), *value);
			}

			for (const auto& [es, axis] : sticks)
			{
				const InputBinding* input = pad.find(es);
				if (input == nullptr || input->type != InputBinding::Type::Axis)
					continue;

				// ES records "up" and "left": the opposite direction is the other sign
				std::string id = std::to_string(input->id);
				bool negative = input->value < 0;
				config.set(player + axis + "_minus_axis", (negative ? "-" : "+") + id);
				config.set(player + axis + "_plus_axis", (negative ? "+" : "-") + id);
			}

			config.set(player + "joypad_index", pad.deviceIndex);
			config.set(player + "analog_dpad_mode", core.analogDpadMode(ctx, pad));
		}

		// Hotkeys on player 1's pad: hold the hotkey button, then press another one
		if (!pads.empty())
		{
			const Controller& pad = pads.front();
			const InputBinding* hotkey = pad.find("hotkey");
			if (hotkey != nullptr && hotkey->type == InputBinding::Type::Button)
			{
				config.set("input_enable_hotkey_btn", hotkey->id);

				for (const auto& [es, action] : hotkeys)
				{
					const InputBinding* input = pad.find(es);
					if (input == nullptr)
						continue;
					if (auto value = inputValue(*input))
						config.set(std::string("input_") + action + "_" + typeSuffix(*input), *value);
				}
			}
		}

		// devices other than the RetroPad (multitap, mouse...) asked by the core
		for (int p = 1; p <= 4; ++p)
		{
			if (auto device = core.deviceType(ctx, p))
				config.set("input_libretro_device_p" + std::to_string(p), *device);
		}
	}
}   // namespace es::launcher::reference::retroarch
