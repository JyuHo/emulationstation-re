// Compares the size of the window and of the screen in Rust with the C++ code it replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldDisplay.h"

#include <cstdio>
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

	int maybe(int limit)
	{
		return below(2) == 0 ? 0 : 1 + below(limit);
	}

	void checkSize(const OldDisplay::Window& old, const EsScreen& now, const char* what)
	{
		check(old.windowWidth == now.window_width && old.windowHeight == now.window_height && old.screenWidth == now.width && old.screenHeight == now.height &&
		        old.screenOffsetX == now.offset_x && old.screenOffsetY == now.offset_y && old.screenRotate == now.turns,
		    what);
	}

	void checkWindow()
	{
		const EsDisplay chosen = { maybe(3000), maybe(2000), maybe(3000), maybe(2000), maybe(100), maybe(100), below(6) - 1, below(2) == 0 };
		const int width = 1 + below(4000);
		const int height = 1 + below(3000);
		const EsRect monitor = { below(5000) - 1000, below(5000) - 1000, 1 + below(4000), 1 + below(3000) };
		const bool hasMonitor = below(2) == 0;
		check(es_display_is_maximized(&chosen) == (chosen.isWindowed && chosen.windowWidth == 0 && chosen.width == 0), "maximized");

		OldDisplay::Window old;
		old.create(chosen, width, height, hasMonitor ? &monitor : nullptr);
		EsScreen now = es_display_first_size(&chosen, width, height);
		int x = -1;
		int y = -1;
		if (hasMonitor)
			es_display_go_to(&chosen, monitor, &now, &x, &y);
		checkSize(old, now, "first size");
		check(old.x == x && old.y == y, "place of the window");

		if (below(2) == 0)
		{
			old.drawable(chosen, height, width);
			es_display_real_size(&chosen, height, width, &now);
			checkSize(old, now, "real size");
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 500000; ++i)
		checkWindow();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
