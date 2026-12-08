// Unit tests for the Math helpers that convert theme sizes. Built with -DES_TESTS=ON, run with ctest.

#include "math/Misc.h"

#include <cmath>
#include <cstdio>
#include <limits>

static int failures = 0;

static void expect(unsigned int actual, unsigned int expected, const char* what)
{
	if (actual != expected)
	{
		std::fprintf(stderr, "FAIL %s: got %u, expected %u\n", what, actual, expected);
		++failures;
	}
}

// A theme can give a grid tile a negative size: the texture is rasterized at the mirrored size, as
// TextureResource::rasterizeAt() meant to do before its size_t parameters made the check dead.
static void testRasterSize()
{
	expect(Math::rasterSize(128.0f), 128, "positive size");
	expect(Math::rasterSize(127.6f), 128, "rounded up");
	expect(Math::rasterSize(127.4f), 127, "rounded down");
	expect(Math::rasterSize(-64.0f), 64, "negative size is mirrored");
	expect(Math::rasterSize(-63.6f), 64, "negative size is rounded");
	expect(Math::rasterSize(0.0f), 0, "zero");
	expect(Math::rasterSize(0.4f), 0, "below half a pixel");
	expect(Math::rasterSize(std::numeric_limits<float>::quiet_NaN()), 0, "NaN");
	expect(Math::rasterSize(std::numeric_limits<float>::infinity()), 65536, "infinity is capped");
	expect(Math::rasterSize(-1e30f), 65536, "huge negative is capped");
}

int main()
{
	testRasterSize();

	if (failures)
	{
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}

	std::printf("math misc tests passed\n");
	return 0;
}
