// SPDX-License-Identifier: LGPL-3.0-or-later
// This file is part of es-launcher, the game launcher of EmulationStation-RE.
// Copyright (c) 2026 The EmulationStation-RE contributors.

#include "es-launcher/EvdevLayout.h"

#include "es_rust_pad_layout.h"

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
	}   // namespace

	// Read a pad's capabilities from its evdev node. Only paths under /dev/input are
	// opened: the value comes from a controller description, and the launcher must not be
	// tricked into reading an arbitrary file. A node that disappears between the ES scan
	// and the launch is reported as missing rather than as an error.
	std::optional<EvdevLayout> EvdevLayout::read(const std::string& devicePath)
	{
		const EsText path = { reinterpret_cast<const uint8_t*>(devicePath.data()), devicePath.size() };
		if (!es_pad_device_path_ok(path))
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
}   // namespace es::launcher
