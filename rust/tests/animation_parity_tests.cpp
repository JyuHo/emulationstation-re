// Compares the colors between two others in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldAnimation.h"

#include "es_rust.h"

#include <cstdio>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	size_t below(size_t limit)
	{
		return generator() % limit;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void colors()
	{
		const auto first = static_cast<unsigned int>(generator());
		const auto second = static_cast<unsigned int>(generator());
		const float percent = static_cast<float>(below(1001)) / 1000.0f;
		check(OldAnimation::mixColors(first, second, percent) == es_color_mix(first, second, percent), "color " + std::to_string(percent));
	}
}   // namespace

int main()
{
	for (int i = 0; i < 1000000; ++i)
		colors();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
