#pragma once
#ifndef ES_APP_KEYBOARD_CURSOR_H
#define ES_APP_KEYBOARD_CURSOR_H

#include <algorithm>
#include <string>
#include <vector>

// The keys of the keyboard on the screen, one list for each row. The rows do not have the same length.
using KeyboardRows = std::vector<std::vector<std::string>>;

struct KeyboardCursor
{
	int x;
	int y;
};

// Up: the first other key above, else the last row. A row that is too short gives its last key.
inline KeyboardCursor moveKeyboardCursorUp(const KeyboardRows& rows, KeyboardCursor cursor)
{
	const std::string current = rows[cursor.y][cursor.x];
	const auto enterRow = [&](int y)
	{
		cursor.y = y;
		cursor.x = std::min(cursor.x, static_cast<int>(rows[y].size()) - 1);
	};

	enterRow(cursor.y > 0 ? cursor.y - 1 : static_cast<int>(rows.size()) - 1);
	while (cursor.y > 0 && cursor.y + 1 < static_cast<int>(rows.size()) && (rows[cursor.y][cursor.x] == current || rows[cursor.y][cursor.x].empty()))
		enterRow(cursor.y - 1);

	while (cursor.x > 0 && rows[cursor.y][cursor.x].empty())
		cursor.x--;
	return cursor;
}

#endif   // ES_APP_KEYBOARD_CURSOR_H
