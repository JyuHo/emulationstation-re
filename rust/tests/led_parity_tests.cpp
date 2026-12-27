// Compares the rules for the lights of the handheld consoles with the C++ code they replaced, on made-up data.
// Built with -DES_TESTS=ON, run with ctest.

#include "LedColor.h"

#include <cstdio>
#include <initializer_list>
#include <random>
#include <sstream>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			std::printf("FAILED %s\n", what.c_str());
	}

	std::string joined(size_t most, std::initializer_list<const char*> list)
	{
		std::string text;
		for (size_t count = generator() % (most + 1); count > 0; --count)
			text += list.begin()[generator() % list.size()];
		return text;
	}

	// ApiSystem::getLED
	EsLight oldLight(const std::string& entry)
	{
		const auto has = [&entry](const char* part)
		{ return entry.find(part) != std::string::npos; };
		if (has("joystick-left"))
			return ES_LIGHT_RG_VITA_PRO;
		if (has("rgb:kbd_backlight"))
			return ES_LIGHT_CUBEXX;
		if (has("go_s:rgb:joystick_rings"))
			return ES_LIGHT_LEGION_GO_S;
		if (has("go:rgb:joystick_rings"))
			return ES_LIGHT_LEGION_GO;
		if (has("multicolor") || has(":rgb:joystick_rings") || has("rgb:l1"))
			return ES_LIGHT_COLOR;
		if (has("left_joystick"))
			return ES_LIGHT_MONOCHROME;
		return has("l:b1") ? ES_LIGHT_ADDRESSABLE : ES_LIGHT_OTHER;
	}

	// ApiSystem::getLEDColours, that stopped ES when the text was not a color
	void oldRead(const std::string& text, int32_t (&color)[3])
	{
		std::stringstream ss(text);
		std::string token;
		std::getline(ss, token, ' ');
		color[0] = std::stoi(token);
		std::getline(ss, token, ' ');
		color[1] = std::stoi(token);
		std::getline(ss, token);
		color[2] = std::stoi(token);
	}

	// ledMultiIntensity
	std::string oldText(const int32_t (&color)[3], const std::string& index)
	{
		std::string content;
		std::string channels = index;
		for (char& c : channels)
			c = c == '\n' ? ' ' : c;
		std::stringstream names(channels);
		for (std::string channel; names >> channel;)
		{
			const int value = channel == "red" ? color[0] : channel == "green" ? color[1] : channel == "blue" ? color[2] : 0;
			content += (content.empty() ? "" : " ") + std::to_string(value);
		}
		if (content.empty())
			content = std::to_string(color[0]) + " " + std::to_string(color[1]) + " " + std::to_string(color[2]);
		return content;
	}
}   // namespace

int main()
{
	size_t known = 0;
	for (int i = 0; i < 300000; ++i)
	{
		const std::string path = "/sys/class/leds/" + joined(4, { "joystick-left", "rgb:", "kbd_backlight", "go", "_s", ":rgb:", "joystick_rings", "multicolor", "l1", "l:b1", "l:b2", "left_joystick", "l:", "b1", "input3", ":" });
		const EsLight light = es_led_light(Utils::RustText::view(path));
		check(light == oldLight(path), path);
		known += light != ES_LIGHT_OTHER ? 1 : 0;

		int32_t old[3];
		const std::string text = std::to_string(generator() % 256) + " " + std::to_string(generator() % 256) + " " + std::to_string(generator() % 256) + (generator() % 2 == 0 ? "\n" : "");
		oldRead(text, old);
		LedColor color;
		check(color.read(text) && color.toText() == oldText(old, ""), text);

		const std::string index = joined(4, { "red ", "green ", "blue ", "white ", " " }) + (generator() % 2 == 0 ? "\n" : "");
		check(color.toText(index) == oldText(old, index), text + " in the order " + index);
	}

	check(known > 50000, "too few known lights");
	std::printf("%zu known lights\n", known);
	if (failures == 0)
		std::puts("all tests passed");
	return failures == 0 ? 0 : 1;
}
