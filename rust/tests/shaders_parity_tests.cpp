// Compares the shaders of the themes in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldShaders.h"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>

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

	template <size_t count>
	std::string text(const char* const (&parts)[count], int most)
	{
		std::string result;
		for (int i = below(most + 1); i > 0; --i)
			result += parts[below(count)];
		return result;
	}

	void append(void* out, const uint8_t* data, size_t length)
	{
		static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length);
	}

	using OldShaders::view;

	void checkCode()
	{
		static const char* const PARTS[] = { "#version", " 300 es", "\n", "\n", "x", "//", "#vers", "#version 100\n" };
		const std::string file = text(PARTS, 6);
		std::string code;
		es_shader_code(view(file), view("#define VERTEX"), view("#version 1\n"), &code, append);
		check(code == OldShaders::appendVersionAndType(file, "#define VERTEX", "#version 1\n"), "code " + file);
	}

	void checkNumbers()
	{
		static const char* const PARTS[] = { "0", "1", "12", "255", " ", " ", ".", ".00", ".5", "-", "+", "ff", "ff8000", "4278190335", "x", "1.5 ", "0000", "12345678901234567890" };
		const std::string value = text(PARTS, 7);
		float now[4];
		es_shader_four_numbers(view(value), &now);
		// C++ does not say what a color out of 32 bits gives
		const double color = es_text_to_double(view(value));
		if (value.find(".00") == std::string::npos || (color >= 0 && color < 4294967296.0))
			check(memcmp(OldShaders::fourNumbers(value).data(), now, sizeof(now)) == 0, "numbers " + value);
	}

	void checkPreset()
	{
		static const char* const LINES[] = { "shaders", "shader0", "shader1", " shader2 ", "shader3", "parameters", "a", "b", "#a", ";b", "", "c d" };
		static const char* const VALUES[] = { "1", "3", "4", "12", "-1", "x.glsl", "\"y/z.glsl\"", ":/a", "/b", "../c", "a;b", "\"a;;c d\"", " a", "=", "", "\"", " \r", "\t0.5" };
		std::string file;
		for (int i = below(14); i > 0; --i)
			file += LINES[below(std::size(LINES))] + std::string(below(12) == 0 ? "" : "=") + VALUES[below(std::size(VALUES))] + (below(15) == 0 ? "" : "\n");

		OldShaders::Preset now;
		es_shader_preset(
		    view(file), &now,
		    [](void* out, const uint8_t* data, size_t length)
		    { static_cast<OldShaders::Preset*>(out)->shaders.emplace_back(reinterpret_cast<const char*>(data), length); },
		    [](void* out, EsText name, EsText value)
		    { append(&static_cast<OldShaders::Preset*>(out)->parameters[std::string(reinterpret_cast<const char*>(name.data), name.length)], value.data, value.length); });
		const auto old = OldShaders::preset(file);
		check(old.shaders == now.shaders && old.parameters == now.parameters, "preset " + file);
	}

	void checkArea()
	{
		float place[4];
		for (float& value : place)
			value = static_cast<float>(below(40000) - 10000) / 10.0f;

		static const char* const BLURS[] = { "", "1", "5", "5.1", "12.5", "x", "-3", "100" };
		const std::string blur = BLURS[below(std::size(BLURS))];
		const float smaller = es_effect_smaller_for_blur(view(blur));
		check(smaller == OldShaders::blur(blur), "blur " + blur);

		EsEffectArea old = {}, now;
		check(OldShaders::area(place, smaller, old) == es_effect_area(&place, smaller, &now) && memcmp(&old, &now, sizeof(old)) == 0, "area");

		const bool isTurned = below(2) == 0;
		float before[4][4], after[4][4];
		OldShaders::corners(old, isTurned, before);
		es_effect_corners(&old, isTurned, &after);
		check(memcmp(before, after, sizeof(before)) == 0, "corners");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; ++i)
	{
		checkCode();
		checkNumbers();
		checkPreset();
		checkArea();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
