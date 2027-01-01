// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// The orders follow SDL3 (src/joystick/linux/SDL_sysjoystick.c, ConfigJoystick) and RetroArch
// (input/drivers_joypad/udev_joypad.c, udev_add_pad).

#include "es-launcher/EvdevLayout.h"

#include "es_rust.h"
#include "es_rust_pad_layout.h"

#include <cstdlib>
#include <cstring>

namespace es::launcher
{
	namespace
	{
		EsCodes view(const std::vector<int>& codes)
		{
			return { codes.data(), codes.size() };
		}

		void addList(void* out, const int32_t* codes, size_t count) noexcept
		{
			static_cast<std::vector<std::vector<int>>*>(out)->emplace_back(codes, codes + count);
		}

		EsPadNumbering numbering(const std::vector<int>& sdlButtons, const std::vector<int>& udevButtons, const std::vector<int>& sdlAxes,
		    const std::vector<int>& udevAxes, const std::vector<int>& sdlHats)
		{
			return { view(sdlButtons), view(udevButtons), view(sdlAxes), view(udevAxes), view(sdlHats) };
		}

		std::optional<InputBinding> convert(const InputBinding& input, const EsPadNumbering& layout, bool toUdev)
		{
			const EsPadConversion converted = es_pad_convert_binding(static_cast<uint8_t>(input.type), input.id, &layout, toUdev);
			if (!converted.kept)
				return std::nullopt;

			InputBinding result = input;
			result.id = converted.id;
			return result;
		}
	}   // namespace

	// SDL and RetroArch enumerate the same pad's buttons and axes in a different order.
	// Both orders are derived from the evdev capability bits so that bindings made in ES,
	// which speaks SDL's numbering, can be handed to an emulator that reads udev's.
	bool sdlDigitalHats()
	{
		const char* value = std::getenv("SDL_JOYSTICK_LINUX_DIGITAL_HATS");
		const EsText text = { reinterpret_cast<const uint8_t*>(value), value != nullptr ? std::strlen(value) : 0 };
		return es_pad_digital_hats(text);
	}

	// Build both enumerations from the evdev capabilities. Buttons come first: SDL puts
	// joystick buttons (BTN_JOYSTICK and up) before the gamepad ones, while RetroArch
	// scans the whole key range in ascending order. Axes are filtered the same way in
	// both APIs, but SDL treats a digital hat as one hat while udev lists its two axes.
	EvdevLayout EvdevLayout::fromCapabilities(std::string name, std::vector<int> keys, std::vector<Abs> abs, bool digitalHats)
	{
		EvdevLayout layout;
		layout.mName = std::move(name);

		std::vector<EsPadAxis> axes;
		for (const Abs& a : abs)
			axes.push_back({ a.code, a.minimum, a.maximum, a.fuzz, a.flat, a.resolution });

		std::vector<std::vector<int>> lists;
		es_pad_layout(view(keys), { axes.data(), axes.size() }, digitalHats, &lists, addList);
		layout.mSdlButtons = std::move(lists[0]);
		layout.mUdevButtons = std::move(lists[1]);
		layout.mSdlAxes = std::move(lists[2]);
		layout.mUdevAxes = std::move(lists[3]);
		layout.mSdlHats = std::move(lists[4]);
		return layout;
	}

	std::optional<InputBinding> EvdevLayout::sdlToUdev(const InputBinding& input) const
	{
		const EsPadNumbering layout = numbering(mSdlButtons, mUdevButtons, mSdlAxes, mUdevAxes, mSdlHats);
		return convert(input, layout, true);
	}

	std::optional<InputBinding> EvdevLayout::udevToSdl(const InputBinding& input) const
	{
		const EsPadNumbering layout = numbering(mSdlButtons, mUdevButtons, mSdlAxes, mUdevAxes, mSdlHats);
		return convert(input, layout, false);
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
		const EsPadNumbering layout = numbering(mSdlButtons, mUdevButtons, mSdlAxes, mUdevAxes, mSdlHats);
		return es_pad_same_numbering(&layout);
	}
}   // namespace es::launcher
