// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// Adapted from batocera-launch-dolphin, Copyright (c) 2026 The Batocera Team.

// The C++ code that es-launch/src/dolphin_pads.rs replaced.
#include "reference/DolphinGenerator.h"

#include "reference/DolphinPadControls.h"
#include "reference/DolphinProfiles.h"
#include "util/Gamepad.h"
#include "util/IniFile.h"

#include <algorithm>

namespace es::launcher::reference
{
	namespace fs = std::filesystem;
	using util::IniFile;
	using util::PadControl;

	std::string control(PadControl c)
	{
		// in the order of PadControl
		static constexpr const char* names[] = {
			"`Button S`",
			"`Button E`",
			"`Button W`",
			"`Button N`",
			"`Back`",
			"`Guide`",
			"`Start`",
			"`Thumb L`",
			"`Thumb R`",
			"`Shoulder L`",
			"`Shoulder R`",
			"`Pad N`",
			"`Pad S`",
			"`Pad W`",
			"`Pad E`",
			"`Trigger L`",
			"`Trigger R`",
		};
		static_assert(std::size(names) == static_cast<size_t>(PadControl::RightTrigger) + 1);
		return names[static_cast<size_t>(c)];
	}

	void setStick(IniFile& ini, const std::string& section, const std::string& name, const Stick& stick, const Stick& keys)
	{
		ini.set(section, name + keys.up, stick.up);
		ini.set(section, name + keys.down, stick.down);
		ini.set(section, name + keys.left, stick.left);
		ini.set(section, name + keys.right, stick.right);
	}

	namespace
	{
		// The name SDL_GAMECONTROLLERCONFIG gives the pad, as Dolphin writes it
		std::string sdlName(const Controller& pad)
		{
			std::string name = pad.name;
			std::ranges::replace(name, ',', '.');
			return name;
		}
	}   // namespace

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

	void setRumble(const LaunchContext& ctx, IniFile& ini, const std::string& section)
	{
		if (ctx.settings.getBool("rumble", true))
			ini.set(section, "Rumble/Motor", "`Motor`");
	}

	namespace
	{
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

		// the keyboard keys batocera-launch uses when no pad is assigned
		constexpr std::pair<util::HotkeyAction, const char*> keyboardHotkeys[] = {
			{ util::HotkeyAction::Exit, "Escape" },
			{ util::HotkeyAction::Menu, "F10" },
			{ util::HotkeyAction::Screenshot, "F9" },
			{ util::HotkeyAction::LoadState, "F8" },
			{ util::HotkeyAction::SaveState, "F5" },
			{ util::HotkeyAction::NextSlot, "@(Shift+F1)" },
			{ util::HotkeyAction::PreviousSlot, "@(Shift+F2)" },
			{ util::HotkeyAction::FastForward, "Tab" },
		};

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
			setStick(ini, section, "D-Pad", dPad);
			setStick(ini, section, "Main Stick", leftStick);
			setStick(ini, section, "C-Stick", rightStick);
			setRumble(ctx, ini, section);
			setPadTuning(ctx, ini, section, static_cast<int>(i) + 1);
		}
	}

	void DolphinGenerator::writeHotkeys(const LaunchContext& ctx, IniFile& ini)
	{
		ini.removeSection("Hotkeys");

		const bool incremental = ctx.settings.getBool("incrementalsavestates", true);
		const Controller* pad = util::firstPlayer(ctx);
		if (pad == nullptr)
		{
			ini.set("Hotkeys", "Device", "XInput2/0/Virtual core pointer");
			for (const auto& [action, key] : keyboardHotkeys)
				ini.set("Hotkeys", hotkeyName(action, incremental), key);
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
}   // namespace es::launcher::reference
