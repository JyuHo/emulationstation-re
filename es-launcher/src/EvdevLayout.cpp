// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.
// The orders follow SDL3 (src/joystick/linux/SDL_sysjoystick.c, ConfigJoystick) and RetroArch
// (input/drivers_joypad/udev_joypad.c, udev_add_pad).

#include "es-launcher/EvdevLayout.h"

#include "es_rust.h"

#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace es::launcher
{
	namespace
	{
		// evdev reports capabilities as one bit per code in a byte array. The arrays are
		// sized in unsigned longs, since the ioctl works on machine words and not bytes.
		constexpr size_t longBits = sizeof(unsigned long) * 8;
		constexpr size_t nbits(size_t x)
		{
			return (x + longBits - 1) / longBits;
		}

		bool testBit(const unsigned long* bits, int bit)
		{
			return (bits[bit / longBits] >> (bit % longBits)) & 1UL;
		}

		EsCodes view(const std::vector<int>& codes)
		{
			return { codes.data(), codes.size() };
		}

		void addList(void* out, const int32_t* codes, size_t count) noexcept
		{
			static_cast<std::vector<std::vector<int>>*>(out)->emplace_back(codes, codes + count);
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
				result.id = es_pad_convert(input.id, view(fromButtons), view(toButtons));
				break;

			case InputBinding::Type::Axis:
				result.id = es_pad_convert(input.id, view(fromAxes), view(toAxes));
				break;

			case InputBinding::Type::Hat:
			{
				const std::vector<int> udevHats{ 0, 1, 2, 3 };
				result.id = toUdev ? es_pad_convert(input.id, view(sdlHats), view(udevHats)) : es_pad_convert(input.id, view(udevHats), view(sdlHats));
				break;
			}

			case InputBinding::Type::Key:
				return result;
			}

			return result.id < 0 ? std::nullopt : std::optional(result);
		}
	}   // namespace

	// SDL and RetroArch enumerate the same pad's buttons and axes in a different order.
	// Both orders are derived from the evdev capability bits so that bindings made in ES,
	// which speaks SDL's numbering, can be handed to an emulator that reads udev's.
	bool sdlDigitalHats()
	{
		const char* value = std::getenv("SDL_JOYSTICK_LINUX_DIGITAL_HATS");
		if (value == nullptr || value[0] == 0)
			return true;
		return std::strcmp(value, "0") != 0 && std::strcmp(value, "false") != 0;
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

	// Read a pad's capabilities from its evdev node. Only paths under /dev/input are
	// opened: the value comes from a controller description, and the launcher must not be
	// tricked into reading an arbitrary file. A node that disappears between the ES scan
	// and the launch is reported as missing rather than as an error.
	std::optional<EvdevLayout> EvdevLayout::read(const std::string& devicePath)
	{
		if (devicePath.empty() || !devicePath.starts_with("/dev/input/"))
			return std::nullopt;

		int fd = open(devicePath.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
		if (fd < 0)
			return std::nullopt;

		unsigned long keybit[nbits(KEY_MAX)] = {};
		unsigned long absbit[nbits(ABS_MAX)] = {};
		char name[256] = {};

		if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybit)), keybit) < 0 || ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbit)), absbit) < 0)
		{
			close(fd);
			return std::nullopt;
		}
		if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) < 0)
			name[0] = 0;

		std::vector<int> keys;
		for (int code = 0; code < KEY_MAX; ++code)
			if (testBit(keybit, code))
				keys.push_back(code);

		std::vector<Abs> abs;
		for (int code = 0; code < ABS_MAX; ++code)
		{
			if (!testBit(absbit, code))
				continue;
			input_absinfo info{};
			if (ioctl(fd, EVIOCGABS(code), &info) < 0)
				continue;
			abs.push_back({ code, info.minimum, info.maximum, info.fuzz, info.flat, info.resolution });
		}

		close(fd);
		return fromCapabilities(name, std::move(keys), std::move(abs), sdlDigitalHats());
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
}   // namespace es::launcher
