// Compares the brightness of the lights in Rust with the C++ code it replaced: ApiSystemLedbright.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void checkLight()
	{
		static const std::string parts[] = { "multicolor", ":rgb:joystick_rings", "rgb:l1", "rgb:r1", "l:r1", "l:g1", "r:b2", "r:r3", "l:w1",
			"left_joystick", "rgb:kbd_backlight", "joystick-left", "go", "input3::capslock" };
		std::string directory = "/sys/class/leds/" + parts[below(std::size(parts))];
		if (below(3) == 0)
			directory += parts[below(std::size(parts))];
		const auto has = [&directory](const char* part)
		{ return directory.find(part) != std::string::npos; };

		const bool hasRing = below(2) == 0;
		const bool isMain = has("multicolor") || has(":rgb:joystick_rings") || has("rgb:l1") || (has("l:r1") && !hasRing) || has("left_joystick") ||
		    has("rgb:kbd_backlight") || has("joystick-left");
		check(es_led_is_main(Utils::RustText::view(directory), hasRing) == isMain, directory);
	}

	// All the names that the Retroid and Ayn consoles have
	void checkChannels()
	{
		for (const std::string side : { "l:", "r:", "rgb:" })
			for (const std::string color : { "r", "g", "b", "w", "l" })
				for (const std::string number : { "1", "2", "3", "4" })
				{
					std::string directory = "/sys/class/leds/";
					directory += side + color + number;
					const auto has = [&directory](const char* part)
					{ return directory.find(part) != std::string::npos; };
					int channel = -1;
					if (has("/l:") || has("/r:"))
						channel = has(":r") ? 0 : has(":g") ? 1
						    : has(":b")                     ? 2
						                                    : -1;
					check(es_led_channel(Utils::RustText::view(directory)) == channel, directory);
				}
	}

	void checkBrightness()
	{
		const int max = 1 + below(1000);
		int value = below(max + 1);
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		check(es_led_percent(value, max) == static_cast<int>(static_cast<uint32_t>((value / (float)max * 100.0f) + 0.5f)), "percent");

		value = below(101);
		const float factor = static_cast<float>(value) / 100.0f;
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		check(es_led_value(value, max) == static_cast<int>(factor * max + 0.5f), "value");

		int32_t color[3] = { below(256), below(256), below(256) };
		int32_t before[3];
		for (int i = 0; i < 3; ++i)
			// NOLINTNEXTLINE(bugprone-incorrect-roundings)
			before[i] = static_cast<int>(color[i] * factor + 0.5f);

		char text[32];
		std::snprintf(text, sizeof(text), below(2) == 0 ? "%d %d %d" : "%02X%02x%02X", color[0], color[1], color[2]);
		int32_t read[3];
		es_led_color(Utils::RustText::view(text), &read);
		check(std::equal(color, color + 3, read), text);

		es_led_dim(&color, value);
		check(std::equal(before, before + 3, color), "a color with less light");
	}
}   // namespace

int main()
{
	checkChannels();
	for (int i = 0; i < 1000000; ++i)
	{
		checkLight();
		checkBrightness();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
