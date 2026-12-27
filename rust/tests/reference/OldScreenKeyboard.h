#pragma once

// The C++ code of GuiKeyboardLayout.cpp before the Rust port, for keyboard_parity_tests.cpp.

#include <algorithm>
#include <set>
#include <string>
#include <vector>

inline std::vector<std::vector<std::string>> kbLayout = {
	{ "KEY_ESC", "", "KEY_F1", "KEY_F2", "KEY_F3", "KEY_F4", "KEY_F5", "KEY_F6", "KEY_F7", "KEY_F8", "KEY_F9", "KEY_F10", "KEY_F11", "KEY_F12", "KEY_PRINT", "KEY_SCROLLLOCK", "KEY_PAUSE", "KEY_NONE" },
	{ "KEY_GRAVE", "KEY_1", "KEY_2", "KEY_3", "KEY_4", "KEY_5", "KEY_6", "KEY_7", "KEY_8", "KEY_9", "KEY_0", "KEY_MINUS", "KEY_EQUAL", "KEY_BACKSPACE", "KEY_INSERT", "KEY_HOME", "KEY_PAGEUP", "KEY_NUMLOCK", "KEY_KPSLASH", "KEY_KPASTERISK", "KEY_KPMINUS" },
	{ "KEY_TAB", "KEY_Q", "KEY_W", "KEY_E", "KEY_R", "KEY_T", "KEY_Y", "KEY_U", "KEY_I", "KEY_O", "KEY_P", "KEY_LEFTBRACE", "KEY_RIGHTBRACE", "KEY_BACKSLASH", "KEY_DELETE", "KEY_END", "KEY_PAGEDOWN", "KEY_KP7", "KEY_KP8", "KEY_KP9", "KEY_KPPLUS" },
	{ "KEY_CAPSLOCK", "KEY_A", "KEY_S", "KEY_D", "KEY_F", "KEY_G", "KEY_H", "KEY_J", "KEY_K", "KEY_L", "KEY_SEMICOLON", "KEY_APOSTROPHE", "KEY_ENTER", "KEY_ENTER", "", "", "", "KEY_KP4", "KEY_KP5", "KEY_KP6", "KEY_KPPLUS", "BTN_LEFT", "BTN_MIDDLE", "BTN_RIGHT" },
	{ "KEY_LEFTSHIFT", "KEY_Z", "KEY_X", "KEY_C", "KEY_V", "KEY_B", "KEY_N", "KEY_M", "KEY_COMMA", "KEY_DOT", "KEY_SLASH", "KEY_RIGHTSHIFT", "KEY_RIGHTSHIFT", "KEY_RIGHTSHIFT", "", "KEY_UP", "", "KEY_KP1", "KEY_KP2", "KEY_KP3", "KEY_KPENTER", "BTN_LEFT", "BTN_MIDDLE", "BTN_RIGHT" },
	{ "KEY_LEFTCTRL", "KEY_LEFTMETA", "KEY_LEFTALT", "KEY_SPACE", "KEY_SPACE", "KEY_SPACE", "KEY_SPACE", "KEY_SPACE", "KEY_SPACE", "KEY_RIGHTALT", "KEY_RIGHTMETA", "KEY_MENU", "KEY_RIGHTCTRL", "KEY_RIGHTCTRL", "KEY_LEFT", "KEY_DOWN", "KEY_RIGHT", "KEY_KP0", "KEY_KP0", "KEY_KPDOT", "KEY_KPENTER", "BTN_LEFT", "BTN_MIDDLE", "BTN_RIGHT" }
};

struct OldPlace
{
	int x;
	int y;
};

inline std::string replace(const std::string& text, const std::string& what, const std::string& with)
{
	std::string result = text;
	size_t position = 0;
	while ((position = result.find(what, position)) != std::string::npos)
	{
		result = result.substr(0, position) + with + result.substr(position + what.length());
		position += with.length();
	}
	return result;
}

inline std::vector<std::string> extractStrings(const std::string& text, const std::string& start, const std::string& end)
{
	std::vector<std::string> result;
	size_t position = 0;
	while ((position = text.find(start, position)) != std::string::npos)
	{
		const size_t inside = position + start.size();
		const size_t last = text.find(end, inside);
		if (last == std::string::npos)
			break;
		result.push_back(text.substr(inside, last - inside));
		position = last + end.size();
	}
	return result;
}

inline OldPlace oldFind(const std::string& sel)
{
	int mX = 0;
	int mY = 0;
	for (int y = 0; y < (int)kbLayout.size(); y++)
	{
		for (int x = 0; x < (int)kbLayout[y].size(); x++)
		{
			if (kbLayout[y][x] == sel)
			{
				mX = x;
				mY = y;
				break;
			}
		}
	}
	return { mX, mY };
}

// left, right, up, down
inline OldPlace oldMove(OldPlace from, int direction)
{
	int x = from.x;
	int y = from.y;
	const std::string current = kbLayout[from.y][from.x];

	if (direction == 0)
	{
		if (x == 0)
			x = kbLayout[from.y].size() - 1;
		else
			x--;

		while (x > 0 && (kbLayout[y][x] == "" || kbLayout[y][x] == current))
			x--;
	}
	else if (direction == 1)
	{
		if (x + 1 >= (int)kbLayout[from.y].size())
			x = 0;
		else
			x++;

		while (x + 1 < (int)kbLayout[from.y].size() && (kbLayout[y][x] == "" || kbLayout[y][x] == current))
			x++;

		if (x + 1 == (int)kbLayout[from.y].size() && (kbLayout[y][x] == "" || kbLayout[y][x] == current))
			x = 0;
	}
	else if (direction == 3)
	{
		y++;

		while (y < (int)kbLayout.size() && (kbLayout[y][x] == current || kbLayout[y][x] == ""))
			y++;

		if (y >= (int)kbLayout.size())
			y = 0;

		if (x >= (int)kbLayout[y].size())
			x = kbLayout[y].size() - 1;

		while (x > 0 && kbLayout[y][x] == "")
			x--;
	}
	else if (direction == 2)
	{
		y--;

		// The old code read out of the rows that are shorter: repaired
		const auto last = [&]
		{ x = std::min(x, (int)kbLayout[std::max(y, 0)].size() - 1); };
		if (y >= 0)
			last();
		while (y > 0 && (kbLayout[y][x] == current || kbLayout[y][x] == ""))
		{
			y--;
			last();
		}

		if (y < 0)
			y = kbLayout.size() - 1;

		if (x >= (int)kbLayout[y].size())
			x = kbLayout[y].size() - 1;

		while (x > 0 && kbLayout[y][x] == "")
			x--;
	}
	return { x, y };
}

inline std::string oldPaint(const std::string& original, const std::set<std::string>& activeKeys, const std::set<std::string>& selectedKeys, const std::string& keyName)
{
	auto svg = original;
	auto rects = extractStrings(original, "<rect", "/>");

	if (selectedKeys.size() > 0)
	{
		// Set selected key red
		for (const auto& activeKey : selectedKeys)
		{
			for (const auto& rect : rects)
			{
				if (rect.find("\"" + activeKey + "\"") != std::string::npos)
				{
					auto resp = replace(rect, "fill:#808080", "fill:#395DAE");
					svg = replace(svg, rect, resp);
				}
			}
		}
	}
	else
	{
		// Set active key red
		for (const auto& activeKey : activeKeys)
		{
			for (const auto& rect : rects)
			{
				if (rect.find("\"" + activeKey + "\"") != std::string::npos)
				{
					auto resp = replace(rect, "fill:#808080", "fill:#AB4F6F");
					svg = replace(svg, rect, resp);
				}
			}
		}
	}

	// Set selected key blue
	rects = extractStrings(svg, "<rect", "/>");
	for (const auto& rect : rects)
	{
		if (rect.find("\"" + keyName + "\"") != std::string::npos)
		{
			auto resp = replace(rect, "fill:#808080", "fill:#597DCE");
			resp = replace(resp, "fill:#395DAE", "fill:#698DDE");
			resp = replace(resp, "fill:#AB4F6F", "fill:#698DDE");
			svg = replace(svg, rect, resp);
		}
	}

	svg = replace(svg, "fill:#333333", "fill:#242424");
	svg = replace(svg, "fill:#808080", "fill:#404040");

	// Optimize required size
	svg = replace(svg, ";fill-opacity:1;fill-rule:nonzero;stroke:none", "");
	svg = replace(svg, ";stroke-linejoin:round;stroke-miterlimit:4;stroke-dasharray:none;stroke-dashoffset:0;stroke-opacity:1;paint-order:stroke markers fill", "");
	svg = replace(svg, ";stroke-width:3.6312573", "");
	svg = replace(svg, ";stroke-width:4.4454608", "");
	svg = replace(svg, ";stroke-width:5.34725142", "");
	svg = replace(svg, ";stroke-width:5.31482887", "");
	svg = replace(svg, ";stroke-width:5.14240026", "");
	svg = replace(svg, "inkscape:connector-curvature=\"0\"", "");
	return svg;
}
