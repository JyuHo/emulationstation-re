// Compares the clock logic, now in Rust, with the C++ ClockComponent it replaced (reference/OldClock.h). Built with
// -DES_TESTS=ON, run with ctest.

#include "reference/OldClock.h"

#include "es_rust_clock.h"
#include "utils/RustText.h"

#include <cstdio>
#include <iterator>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced
	EsDate askedDate = {};
	int askedCount = 0;

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what.c_str());
	}

	extern "C" EsDate askDate()
	{
		++askedCount;
		return askedDate;
	}
}   // namespace

int main()
{
	for (int i = 0; i < 3000; ++i)
	{
		OldClock::Clock old;
		int elapsed = 0;

		for (int frame = 0, frames = 1 + below(12); frame < frames; ++frame)
		{
			const int delta = below(2500);
			const bool drawClock = below(6) != 0;
			const bool clock12 = yes();

			if (below(3) == 0)
			{
				// Around the year 2000, where the old code starts showing a clock
				static const int YEARS[] = { 0, 69, 70, 99, 100, 101, 102, 126 };
				askedDate = { YEARS[below(static_cast<int>(std::size(YEARS)))], below(12), 1 + below(28), below(24), below(60), below(60) };
			}

			askedCount = 0;
			const OldClock::Result expected = old.update(delta, drawClock, clock12, []
			    { return askDate(); });
			const int oldAsked = askedCount;

			askedCount = 0;
			OldClock::Result actual;
			EsClockUpdate state = {};
			es_clock_update(&elapsed, delta, drawClock, clock12, askDate, &state, &actual.text, Utils::RustText::append);
			actual.visible = state.visible;
			actual.hasText = state.hasText;
			const int newAsked = askedCount;

			check(expected.visible == actual.visible, "visible");
			check(expected.hasText == actual.hasText, "has a text");
			check(expected.text == actual.text, "text");
			check(oldAsked == newAsked, "asks the time");
		}
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
