// Compares the animations of the themes in Rust with the C++ code it replaced (reference/).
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

	void animations()
	{
		static const int DURATIONS[] = { 0, 1, 16, 100, 250, 333, 1000, 5000 };
		const OldAnimation::Animation animation = { DURATIONS[below(std::size(DURATIONS))], static_cast<int>(below(5)) - 1, below(2) == 0,
			static_cast<OldAnimation::EasingMode>(below(9)) };
		const EsAnimationRules rules = { animation.duration, animation.repeat, animation.autoReverse, static_cast<uint8_t>(animation.easingMode) };
		OldAnimation::StoryAnimation old{ &animation };
		EsAnimationProgress progress = {};

		const int step = 1 + static_cast<int>(below(120));
		for (int i = 0; i < 300; ++i)
		{
			const int elapsed = below(9) == 0 ? static_cast<int>(below(500)) : step;
			float value = -1.0f;
			const bool running = old.update(elapsed);
			const bool now = es_animation_update(&progress, &rules, elapsed, &value);
			// The old code had more decimals for the sinuses
			const float error = animation.easingMode == OldAnimation::Bump ? 1e-6f : 0.0f;
			check(running == now && std::fabs(old.currentValue - value) <= error, "easing " + std::to_string(animation.easingMode) + " step " + std::to_string(i) + " of " + std::to_string(animation.duration) + ": " + std::to_string(old.currentValue) + " " + std::to_string(value));
			check(old._currentTime == progress.time && old._repeatCount == progress.repeats && old._isReversed == progress.is_reversed, "time");
			if (!running)
				break;
		}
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
	for (int i = 0; i < 10000; ++i)
		animations();
	for (int i = 0; i < 1000000; ++i)
		colors();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
