// The cursor of the keyboard on the screen: its rows do not have the same length, and "up" read after the end of the
// shorter ones.
// Built with -DES_TESTS=ON, run with ctest.

#include "KeyboardCursor.h"

#include <cstdio>

namespace
{
	int failures = 0;

	void check(bool result, const char* what)
	{
		if (!result && ++failures <= 10)
			std::fprintf(stderr, "FAILED: %s\n", what);
	}

	const KeyboardRows ROWS = {
		{ "ESC", "", "F1" },
		{ "A", "B", "C" },
		{ "D", "", "E", "LEFT", "RIGHT" },
		{ "G", "SPACE", "SPACE", "LEFT", "RIGHT" },
	};

	std::string up(int x, int y)
	{
		const KeyboardCursor cursor = moveKeyboardCursorUp(ROWS, { x, y });
		check(cursor.y >= 0 && cursor.y < static_cast<int>(ROWS.size()), "a row that exists");
		check(cursor.x >= 0 && cursor.x < static_cast<int>(ROWS.at(cursor.y).size()), "a key that exists");
		return ROWS.at(cursor.y).at(cursor.x);
	}
}   // namespace

int main()
{
	// The rows above the buttons of the mouse are shorter
	check(up(4, 2) == "C", "from the button of the mouse");
	check(up(3, 3) == "C", "from the second row of the button");

	check(up(0, 1) == "ESC", "one row above");
	check(up(1, 3) == "B", "an empty place is left out");
	check(up(1, 1) == "ESC", "an empty place of the first row");
	check(up(0, 0) == "G", "from the first row to the last one");

	for (int y = 0; y < static_cast<int>(ROWS.size()); ++y)
		for (int x = 0; x < static_cast<int>(ROWS[y].size()); ++x)
			up(x, y);

	if (failures == 0)
		std::printf("OK\n");
	return failures == 0 ? 0 : 1;
}
