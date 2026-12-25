// Unit tests for the axes in the mappings of SDL. Built with -DES_TESTS=ON, run with ctest.

#include "SdlAxis.h"

#include <cstdio>

static int failures = 0;

static void expect(const char* text, int id, int direction)
{
	const SdlAxis axis = readSdlAxis(text);
	if (axis.id != id || axis.direction != direction)
	{
		std::fprintf(stderr, "FAIL \"%s\": got axis %d direction %d, expected axis %d direction %d\n", text, axis.id, axis.direction, id, direction);
		++failures;
	}
}

int main()
{
	expect("0", 0, 1);
	expect("2", 2, 1);
	expect("12", 12, 1);

	// An inverted axis was read as the axis 0, in the normal direction
	expect("0~", 0, -1);
	expect("2~", 2, -1);
	expect("12~", 12, -1);

	expect("", 0, 1);
	expect("~", 0, -1);

	if (failures)
	{
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return 1;
	}

	std::printf("SDL axis tests passed\n");
	return 0;
}
