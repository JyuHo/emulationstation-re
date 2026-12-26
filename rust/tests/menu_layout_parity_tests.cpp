// Compares the size of the menus in Rust with the C++ code it replaced: MenuComponentMetrics.h, MenuComponentLayout.cpp,
// MenuComponentButtons.cpp and MenuComponentRows.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float length(int limit)
	{
		return static_cast<float>(below(limit * 16)) / 16.0f;
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	EsMenuScreen randomScreen()
	{
		static const EsMenuScreen usual[] = { { 1920, 1080 }, { 1280, 720 }, { 640, 480 }, { 480, 320 }, { 720, 720 }, { 1080, 1920 } };
		if (below(2) == 0)
			return usual[below(6)];
		return { 100 + below(4000), 100 + below(4000) };
	}

	float oldTitle(EsMenuScreen screen, float letters, const float* subtitle)
	{
		return (letters + (subtitle ? (screen.height * 0.05f) : (screen.height * 0.0637f)) + (subtitle ? *subtitle + (screen.height * 0.019f) : 0));
	}

	float oldWidth(EsMenuScreen screen)
	{
		return (float)std::min(screen.height, (int)(screen.width * 0.90f));
	}

	void checkMenu(EsMenuScreen screen)
	{
		const float letters = length(100);
		const float subtitleHeight = length(100);
		const float* subtitle = below(2) == 0 ? &subtitleHeight : nullptr;
		const float title = oldTitle(screen, letters, subtitle);
		check(es_menu_title(screen, letters, subtitle) == title, "title");
		const float above = letters + screen.height * 0.05f;
		check(es_menu_title_part(screen, letters, subtitleHeight) == above / oldTitle(screen, letters, &subtitleHeight), "part of the title");
		check(es_menu_width(screen) == oldWidth(screen), "width");

		const float text = length(100);
		const float noButtons = text + (screen.height * 0.0296296);
		check(es_menu_no_buttons(screen, text) == noButtons, "no buttons");

		std::vector<float> rows(below(40));
		for (float& row : rows)
			row = length(120);
		const bool hasTabs = below(3) == 0;
		const float tabs = hasTabs ? length(100) : 0;
		const float mostAsked = below(3) == 0 ? length(1500) : 0;

		const float maxHeight = mostAsked <= 0 ? screen.height * 0.75f : mostAsked;
		float total = 0;
		for (const float row : rows)
			total += row;
		float height = title + total + noButtons + 2;
		if (hasTabs)
			height += tabs;
		if (height > maxHeight)
		{
			height = title + noButtons;
			size_t i = 0;
			while (i < rows.size())
			{
				const float rowHeight = rows[i];
				if (height + rowHeight < maxHeight)
					height += rowHeight;
				else
					break;
				i++;
			}
		}

		const EsMenuAround around = { title, tabs, noButtons, mostAsked };
		float size[2];
		es_menu_size(screen, &around, { rows.data(), rows.size() }, &size);
		check(size[0] == oldWidth(screen) && size[1] == height, "size");
	}

	void checkButtons(EsMenuScreen screen)
	{
		std::vector<float> widths(1 + below(8));
		for (float& width : widths)
			width = length(600);
		const float buttonHeight = length(120);
		const double across = screen.width * 0.0052083333;
		const double down = screen.height * 0.0296296;

		float rowWidth = (float)across * widths.size();
		for (const float width : widths)
			rowWidth += width;
		std::vector<float> parts(widths.size());
		const EsMenuButtons row = es_menu_button_row(screen, { widths.data(), widths.size() }, buttonHeight, parts.data());
		const float rowHeight = buttonHeight + down + 2;
		check(row.size[0] == rowWidth && row.size[1] == rowHeight && row.shadow == 2 / rowHeight, "row of buttons");
		for (size_t i = 0; i < widths.size(); i++)
		{
			const float part = (widths[i] + across) / rowWidth;
			check(parts[i] == part, "part of a button");
		}

		float buttonWidth = 0;
		for (const float width : widths)
			buttonWidth = std::max(buttonWidth, width);
		const float each = buttonHeight + down / 2;
		const float columnWidth = buttonWidth + across;
		const float columnHeight = each * (float)widths.size() + down / 2;
		const EsMenuButtons column = es_menu_button_column(screen, { widths.data(), widths.size() }, buttonHeight);
		check(column.width == buttonWidth && column.size[0] == columnWidth && column.size[1] == columnHeight, "column of buttons");
	}

	void checkIcons()
	{
		for (const std::string name : { "audio", "keyboard", "joystick", "mouse", "unknown", "iconCloud", "iconOnline", "iconQuit", "Audio", "" })
		{
			const std::string file = name == "iconCloud" ? ":/cloud.svg" : name == "iconOnline" ? ":/online.svg"
			                                                                                    : "";
			std::string label;
			if (name == "audio")
				label = "\uf028";
			else if (name == "keyboard")
				label = "\uf11c";
			else if (name == "joystick")
				label = "\uf11b";
			else if (name == "mouse")
				label = "\uf124";
			else if (name == "unknown")
				label = "\uf1de";
			check(Utils::RustText::text(es_menu_icon_file(Utils::RustText::view(name))) == file, "picture of an icon");
			check(Utils::RustText::text(es_menu_icon_letter(Utils::RustText::view(name))) == label, "letter of an icon");
		}
	}
}   // namespace

int main()
{
	checkIcons();
	for (int i = 0; i < 1000000; ++i)
	{
		const EsMenuScreen screen = randomScreen();
		checkMenu(screen);
		checkButtons(screen);
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
