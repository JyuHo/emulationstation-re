// Compares the size of the menus in Rust with the C++ code it replaced: MenuComponentMetrics.h, MenuComponentLayout.cpp,
// MenuComponentTitle.cpp, MenuComponentButtons.cpp and MenuComponentRows.cpp. Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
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

	// setTitleImage and onSizeChanged
	void checkPicture(EsMenuScreen screen, const ComponentState& menu, float title)
	{
		const float x = menu->place.position[0] = length(2000);
		const float y = menu->place.position[1] = length(2000);
		const float width = menu->place.size[0] = length(2000);

		float middle[2];
		es_menu_picture_place(menu.get(), &middle);
		check(middle[0] == x + width / 2.0f && middle[1] == y + title / 2.0f, "place of the picture");

		const EsMenuHeader none = es_menu_header(menu.get(), ES_MENU_NO_PICTURE);
		check(none.columns[0] == 1 && none.columns[1] == 0, "title without picture");

		const EsMenuHeader instead = es_menu_header(menu.get(), ES_MENU_PICTURE_INSTEAD);
		check(instead.columns[0] == 0 && instead.columns[1] == 1 && instead.picture[0] == width * 0.85f && instead.picture[1] == title, "picture instead of the title");

		const float iw = title / oldWidth(screen);
		const EsMenuHeader beside = es_menu_header(menu.get(), ES_MENU_PICTURE_BESIDE);
		check(beside.columns[0] == 1 - iw && beside.columns[1] == iw && beside.picture[0] == 1.3f * iw * width && beside.picture[1] == title, "picture beside the title");
	}

	void checkTabs(const ComponentState& menu)
	{
		int tab = 0;
		check(es_menu_tab(menu.get()) == tab, "first tab");
		for (int i = 0; i < 3; ++i)
		{
			const int next = below(3);
			check(es_menu_set_tab(menu.get(), next) == (next != tab), "whether the tab changes");
			tab = next;
			check(es_menu_tab(menu.get()) == tab, "tab");
		}
	}

	void checkMenu(EsMenuScreen screen)
	{
		const ComponentState menu;
		es_menu_init(menu.get());
		checkTabs(menu);

		EsMenuParts parts = { screen, length(100), length(100), length(100), length(200), length(100), below(2) == 0, below(3) == 0, below(3) != 0, below(20) == 0 };
		es_menu_set_parts(menu.get(), &parts);

		const float title = oldTitle(screen, parts.letters, parts.hasSubtitle ? &parts.subtitle : nullptr);
		const float above = parts.letters + screen.height * 0.05f;
		check(es_menu_title_part(menu.get()) == above / oldTitle(screen, parts.letters, &parts.subtitle), "part of the title");
		checkPicture(screen, menu, title);

		const float buttons = parts.hasButtons ? parts.buttons : parts.text + (screen.height * 0.0296296);
		const EsMenuRows around = es_menu_rows(menu.get());
		check(around.title == title && around.buttons == buttons && around.tabs == (parts.hasTabs ? parts.letters * 2 : 0.00001f), "rows around the list");

		std::vector<float> rows(below(40));
		for (float& row : rows)
			row = length(120);
		const float mostAsked = below(3) == 0 ? length(1500) : 0;
		check(es_menu_set_most(menu.get(), mostAsked) == (mostAsked != 0) && !es_menu_set_most(menu.get(), mostAsked), "whether the height changes");

		const float maxHeight = mostAsked <= 0 ? screen.height * 0.75f : mostAsked;
		float total = 0;
		for (const float row : rows)
			total += row;
		float height = title + total + buttons + 2;
		if (parts.hasTabs)
			height += parts.tabs;
		if (height > maxHeight)
		{
			height = title + buttons;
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
		const float width = parts.isFullScreen ? (float)screen.width : oldWidth(screen);
		if (parts.isFullScreen)
			height = (float)screen.height;

		float size[2];
		es_menu_size(menu.get(), { rows.data(), rows.size() }, &size);
		check(size[0] == width && size[1] == height, "size");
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
		const float buttonsHeight = each * (float)widths.size();
		const float columnHeight = buttonsHeight + down / 2;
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
