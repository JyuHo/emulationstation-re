// Compares the numbers of the buttons and axes of made-up pads in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "es-launcher/EvdevLayout.h"
#include "reference/EvdevLayout.h"

#include <algorithm>
#include <cstdio>
#include <linux/input.h>
#include <random>
#include <string>

namespace
{
	using es::launcher::InputBinding;
	using New = es::launcher::EvdevLayout;
	using Old = es::launcher::reference::EvdevLayout;

	int failures = 0;

	void check(bool condition, const char* expression, int line, int pad)
	{
		if (!condition && ++failures <= 20)
			std::fprintf(stderr, "%s:%d: CHECK(%s) failed for pad %d\n", __FILE__, line, expression, pad);
	}

#define CHECK(x, pad) check((x), #x, __LINE__, (pad))

	std::mt19937_64 generator(20261223);   // always the same data, so a failure can be reproduced

	int number(int first, int last)
	{
		return first + static_cast<int>(generator() % static_cast<unsigned>(last - first + 1));
	}

	std::vector<int> randomKeys()
	{
		const int limits[] = { 0, KEY_UP, KEY_DOWN, BTN_MISC, BTN_JOYSTICK, BTN_GAMEPAD, KEY_MAX };
		std::vector<int> keys;
		for (int count = number(0, generator() % 8 == 0 ? 120 : 14); count > 0; --count)
		{
			const int key = generator() % 3 == 0 ? limits[generator() % 7] + number(-2, 2) : generator() % 2 == 0 ? number(BTN_JOYSTICK, BTN_THUMBR)
			                                                                                                       : number(0, KEY_MAX);
			if (std::ranges::find(keys, key) == keys.end())   // Linux gives each code once
				keys.push_back(key);
		}
		return keys;
	}

	template <typename Layout>
	std::vector<typename Layout::Abs> convertAxes(const std::vector<Old::Abs>& axes)
	{
		std::vector<typename Layout::Abs> result;
		for (const Old::Abs& a : axes)
			result.push_back({ a.code, a.minimum, a.maximum, a.fuzz, a.flat, a.resolution });
		return result;
	}

	std::vector<Old::Abs> randomAxes()
	{
		std::vector<Old::Abs> axes;
		for (int code = -1; code <= ABS_MAX; ++code)
		{
			const bool isHat = code >= ABS_HAT0X && code <= ABS_HAT3Y;
			if (generator() % (isHat || code < 6 ? 2 : 6) != 0)
				continue;
			const int maximum = generator() % 2 == 0 ? 1 : number(0, 255);
			axes.push_back({ code, isHat ? -1 : number(-1, 1), maximum, number(0, 3) / 3, number(0, 3) / 3, number(0, 3) / 3 });
		}
		std::ranges::shuffle(axes, generator);
		return axes;
	}

	bool same(const std::optional<InputBinding>& a, const std::optional<InputBinding>& b)
	{
		if (!a || !b)
			return a.has_value() == b.has_value();
		return a->type == b->type && a->id == b->id && a->value == b->value;
	}

	void compare(int pad)
	{
		const std::vector<int> keys = randomKeys();
		const std::vector<Old::Abs> axes = randomAxes();
		const bool areHatsDigital = generator() % 2 == 0;
		const New layout = New::fromCapabilities("Pad", keys, convertAxes<New>(axes), areHatsDigital);
		const Old old = Old::fromCapabilities("Pad", keys, axes, areHatsDigital);
		CHECK(layout.name() == old.name() && layout.sameNumbering() == old.sameNumbering(), pad);

		es::launcher::Controller controller;
		for (const auto type : { InputBinding::Type::Button, InputBinding::Type::Axis, InputBinding::Type::Hat, InputBinding::Type::Key })
		{
			for (int id = -2; id < 130; ++id)
			{
				const InputBinding input{ type, id, number(-1, 1) };
				CHECK(same(layout.sdlToUdev(input), old.sdlToUdev(input)), pad);
				CHECK(same(layout.udevToSdl(input), old.udevToSdl(input)), pad);
				controller.inputs[std::to_string(static_cast<int>(type)) + "/" + std::to_string(id)] = input;
			}
		}

		const auto converted = layout.sdlToUdev(controller);
		const auto reference = old.sdlToUdev(controller);
		CHECK(converted.buttonCount == reference.buttonCount && converted.axisCount == reference.axisCount, pad);
		CHECK(converted.inputs.size() == reference.inputs.size(), pad);
	}
}   // namespace

int main()
{
	for (int pad = 0; pad < 1500; ++pad)
		compare(pad);

	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
