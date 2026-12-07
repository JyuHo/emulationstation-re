// Unit tests for the Wayland display helpers.
#include "utils/WaylandUtil.h"

#include <cstdio>
#include <cstdlib>

namespace
{
	int failures = 0;

	void check(bool condition, const char* expression, int line)
	{
		if (!condition)
		{
			std::fprintf(stderr, "wayland_util_tests.cpp:%d: CHECK(%s) failed\n", line, expression);
			++failures;
		}
	}
}   // namespace

#define CHECK(x) check((x), #x, __LINE__)

int main()
{
	unsetenv("WAYLAND_DISPLAY");
	unsetenv("GAMESCOPE_WAYLAND_DISPLAY");
	CHECK(Wayland::getDisplayName().empty());
	CHECK(!Wayland::isAvailable());

	setenv("WAYLAND_DISPLAY", "wayland-0", 1);
	CHECK(Wayland::getDisplayName() == "wayland-0");
	CHECK(Wayland::isAvailable());

	setenv("GAMESCOPE_WAYLAND_DISPLAY", "gamescope-0", 1);
	CHECK(Wayland::getDisplayName() == "wayland-0");

	unsetenv("WAYLAND_DISPLAY");
	CHECK(Wayland::getDisplayName() == "gamescope-0");
	CHECK(Wayland::isAvailable());

	Wayland::ensureDisplayEnv();
	CHECK(std::string(std::getenv("WAYLAND_DISPLAY")) == "gamescope-0");

	unsetenv("WAYLAND_DISPLAY");
	setenv("WAYLAND_DISPLAY", "", 1);
	CHECK(Wayland::getDisplayName() == "gamescope-0");
	CHECK(Wayland::isAvailable());

	unsetenv("WAYLAND_DISPLAY");
	unsetenv("GAMESCOPE_WAYLAND_DISPLAY");
	return failures == 0 ? 0 : 1;
}
