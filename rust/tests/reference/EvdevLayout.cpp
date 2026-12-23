// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// The orders follow SDL3 (src/joystick/linux/SDL_sysjoystick.c, ConfigJoystick) and RetroArch
// (input/drivers_joypad/udev_joypad.c, udev_add_pad).

// The C++ code that es-utils/src/pad.rs replaced.
#include "EvdevLayout.h"

#include <algorithm>
#include <linux/input.h>

namespace es::launcher::reference
{
	namespace
	{
		// RetroArch's udev driver stops at these counts; a pad with more buttons or axes
		// would be truncated in the emulator, so the launcher builds the same short list.
		constexpr int udevMaxButtons = 64;
		constexpr int udevMaxAxes = 32;

		bool isHatAxis(int code)
		{
			return code >= ABS_HAT0X && code <= ABS_HAT3Y;
		}

		const EvdevLayout::Abs* findAbs(const std::vector<EvdevLayout::Abs>& abs, int code)
		{
			auto it = std::ranges::find(abs, code, &EvdevLayout::Abs::code);
			return it == abs.end() ? nullptr : &*it;
		}

		// GuessIfAxesAreDigitalHat of SDL3. A hat pair is an axis pair whose range is
		// exactly -1..1, unless the device has no calibration data for it; when the
		// environment already asked for digital hats, every pair counts as one. SDL uses
		// the same test, so the launcher must not disagree about which pairs became hats.
		bool digitalHat(const EvdevLayout::Abs* x, const EvdevLayout::Abs* y, bool allDigital)
		{
			if (x == nullptr && y == nullptr)
				return false;
			if (allDigital)
				return true;
			if ((x == nullptr || (x->minimum == -1 && x->maximum == 1)) && (y == nullptr || (y->minimum == -1 && y->maximum == 1)))
				return true;
			auto noFilter = [](const EvdevLayout::Abs* a)
			{ return a == nullptr || (!a->fuzz && !a->flat && !a->resolution); };
			return noFilter(x) && noFilter(y);
		}

		int indexOf(const std::vector<int>& codes, int code)
		{
			auto it = std::ranges::find(codes, code);
			return it == codes.end() ? -1 : static_cast<int>(it - codes.begin());
		}

		// Translate a binding between the two enumerations by evdev code: a button and an
		// axis keep their code, only the index changes. Hats are the exception, since SDL
		// numbers hats and udev numbers the hat axes, so the two lists are crossed. Keys
		// are not gamepad inputs and pass through unchanged; a code missing from the
		// target list means the emulator cannot see that input, so the binding is dropped.
		std::optional<InputBinding> convert(const InputBinding& input,
		    const std::vector<int>& fromButtons, const std::vector<int>& toButtons,
		    const std::vector<int>& fromAxes, const std::vector<int>& toAxes,
		    bool toUdev, const std::vector<int>& sdlHats)
		{
			InputBinding result = input;

			switch (input.type)
			{
			case InputBinding::Type::Button:
			{
				if (input.id < 0 || input.id >= static_cast<int>(fromButtons.size()))
					return std::nullopt;
				int index = indexOf(toButtons, fromButtons[input.id]);
				if (index < 0)
					return std::nullopt;
				result.id = index;
				return result;
			}

			case InputBinding::Type::Axis:
			{
				if (input.id < 0 || input.id >= static_cast<int>(fromAxes.size()))
					return std::nullopt;
				int index = indexOf(toAxes, fromAxes[input.id]);
				if (index < 0)
					return std::nullopt;
				result.id = index;
				return result;
			}

			case InputBinding::Type::Hat:
			{
				if (toUdev)
				{
					if (input.id < 0 || input.id >= static_cast<int>(sdlHats.size()))
						return std::nullopt;
					result.id = sdlHats[input.id];
				}
				else
				{
					int index = indexOf(sdlHats, input.id);
					if (index < 0)
						return std::nullopt;
					result.id = index;
				}
				return result;
			}

			case InputBinding::Type::Key:
				return result;
			}

			return std::nullopt;
		}
	}   // namespace

	// Build both enumerations from the evdev capabilities. Buttons come first: SDL puts
	// joystick buttons (BTN_JOYSTICK and up) before the gamepad ones, while RetroArch
	// scans the whole key range in ascending order. Axes are filtered the same way in
	// both APIs, but SDL treats a digital hat as one hat while udev lists its two axes.
	EvdevLayout EvdevLayout::fromCapabilities(std::string name, std::vector<int> keys, std::vector<Abs> abs, bool digitalHats)
	{
		EvdevLayout layout;
		layout.mName = std::move(name);

		std::ranges::sort(keys);
		auto has = [&](int code)
		{ return std::ranges::binary_search(keys, code); };

		// SDL3
		for (int code : keys)
			if (code >= BTN_JOYSTICK && code < KEY_MAX)
				layout.mSdlButtons.push_back(code);
		for (int code : keys)
			if (code >= 0 && code < BTN_JOYSTICK)
				layout.mSdlButtons.push_back(code);

		bool hatPair[4] = {};
		for (int pair = 0; pair < 4; ++pair)
		{
			int x = ABS_HAT0X + pair * 2;
			if (digitalHat(findAbs(abs, x), findAbs(abs, x + 1), digitalHats))
			{
				hatPair[pair] = true;
				layout.mSdlHats.push_back(pair);
			}
		}

		std::ranges::sort(abs, {}, &Abs::code);
		for (const Abs& a : abs)
		{
			if (a.code < 0 || a.code >= ABS_MAX)
				continue;
			if (isHatAxis(a.code) && hatPair[(a.code - ABS_HAT0X) / 2])
				continue;
			layout.mSdlAxes.push_back(a.code);
		}

		// RetroArch udev
		auto addUdev = [&](int from, int to)
		{
			for (int code = from; code < to && static_cast<int>(layout.mUdevButtons.size()) < udevMaxButtons; ++code)
				if (has(code))
					layout.mUdevButtons.push_back(code);
		};
		addUdev(KEY_UP, KEY_DOWN + 1);
		addUdev(BTN_MISC, KEY_MAX);
		addUdev(0, KEY_UP);
		addUdev(KEY_DOWN + 1, BTN_MISC);

		for (const Abs& a : abs)
		{
			if (a.code < 0 || a.code >= ABS_MISC || isHatAxis(a.code))
				continue;
			if (a.maximum > a.minimum && static_cast<int>(layout.mUdevAxes.size()) < udevMaxAxes)
				layout.mUdevAxes.push_back(a.code);
		}

		return layout;
	}

	std::optional<InputBinding> EvdevLayout::sdlToUdev(const InputBinding& input) const
	{
		return convert(input, mSdlButtons, mUdevButtons, mSdlAxes, mUdevAxes, true, mSdlHats);
	}

	std::optional<InputBinding> EvdevLayout::udevToSdl(const InputBinding& input) const
	{
		return convert(input, mUdevButtons, mSdlButtons, mUdevAxes, mSdlAxes, false, mSdlHats);
	}

	Controller EvdevLayout::sdlToUdev(const Controller& pad) const
	{
		Controller result = pad;
		result.inputs.clear();
		for (const auto& [name, input] : pad.inputs)
			if (auto converted = sdlToUdev(input))
				result.inputs[name] = *converted;
		result.buttonCount = static_cast<int>(mUdevButtons.size());
		result.axisCount = static_cast<int>(mUdevAxes.size());
		return result;
	}

	// True when a binding can be used unchanged: the two APIs agree on every button and
	// axis, and the hats are already numbered in order (SDL starts at zero).
	bool EvdevLayout::sameNumbering() const
	{
		if (mSdlButtons != mUdevButtons || mSdlAxes != mUdevAxes)
			return false;
		for (size_t i = 0; i < mSdlHats.size(); ++i)
			if (mSdlHats[i] != static_cast<int>(i))
				return false;
		return true;
	}
}   // namespace es::launcher::reference
