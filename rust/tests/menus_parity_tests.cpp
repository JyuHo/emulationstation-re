// Compares the tables and the menus of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldMenus.h"

#include "es_rust.h"

#include <cstdio>
#include <random>
#include <string>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	std::vector<EsLength> lengths(std::vector<OldMenus::SizeInfo>& old, int count)
	{
		std::vector<EsLength> now;
		for (int i = 0; i < count; ++i)
		{
			const bool isPixels = below(3) == 0;
			const float value = below(3) == 0 ? 0.0f : (isPixels ? number(200) : number(1));
			old.push_back({ value, isPixels });
			now.push_back({ value, isPixels });
		}
		return now;
	}

	void tables()
	{
		OldMenus::Table old;
		old.mGridSize = Vector2i(1 + below(5), 1 + below(6));
		old.mSize = Vector2f(number(1900), number(1000));
		const auto columns = lengths(old.mColWidths, old.mGridSize.x());
		const auto rows = lengths(old.mRowHeights, old.mGridSize.y());
		const int column = below(8) - 1;
		check(old.getColWidth(column) == es_table_length({ columns.data(), columns.size() }, old.mSize.x(), column), "width of a column");

		std::vector<EsCell> cells;
		const float size[] = { old.mSize.x(), old.mSize.y() };
		for (int i = below(9); i > 0; --i)
		{
			// Some are out of the table or on others
			const OldMenus::Entry entry = { Vector2i(below(old.mGridSize.x()), below(old.mGridSize.y())), Vector2i(1 + below(3), 1 + below(3)), below(3) != 0 };
			old.mCells.push_back(entry);
			cells.push_back({ { entry.pos.x(), entry.pos.y() }, { entry.dim.x(), entry.dim.y() }, entry.canFocus });

			Vector2f pos;
			Vector2f dim;
			float area[4];
			old.area(entry, pos, dim);
			es_table_area(&cells.back(), { columns.data(), columns.size() }, { rows.data(), rows.size() }, size, area);
			check(pos == Vector2f(area[0], area[1]) && dim == Vector2f(area[2], area[3]), "area of a cell");

			const unsigned int border = below(16);
			float lines[4][4];
			const auto oldLines = old.lines(pos, dim, border);
			const int count = es_table_borders(area, border, lines);
			check(static_cast<int>(oldLines.size()) == count, "number of lines");
			for (int line = 0; line < count && line < static_cast<int>(oldLines.size()); ++line)
				check(oldLines[line].from == Vector2f(lines[line][0], lines[line][1]) && oldLines[line].to == Vector2f(lines[line][2], lines[line][3]), "line");
		}

		for (int i = 0; i < 10; ++i)
		{
			old.mCursor = Vector2i(below(old.mGridSize.x()), below(old.mGridSize.y()));
			const auto cell = old.getCellAt(old.mCursor.x(), old.mCursor.y());
			const int found = es_table_find({ cells.data(), cells.size() }, old.mCursor.x(), old.mCursor.y());
			check(cell == nullptr ? found == -1 : cell - old.mCells.data() == found, "cell at a place");

			const int32_t table[] = { old.mGridSize.x(), old.mGridSize.y() };
			const int step = below(2) == 0 ? 1 : -1;
			const bool isAcross = below(2) == 0;
			const int32_t by[] = { isAcross ? step : 0, isAcross ? 0 : step };
			int32_t cursor[] = { old.mCursor.x(), old.mCursor.y() };
			const bool isMoved = es_table_go({ cells.data(), cells.size() }, table, by, cursor);
			check(old.moveCursor(Vector2i(by[0], by[1])) == isMoved, "whether there is another cell");
			check(old.mCursor == Vector2i(cursor[0], cursor[1]), "next cell");
		}
	}

	void rows()
	{
		std::vector<OldMenus::Item> old(below(6));
		for (auto& item : old)
			item = { Vector2f(number(400), number(80)), Vector2f(0, 0), below(2) == 0 };
		std::vector<EsMenuItem> items;
		const auto update = [&]
		{
			items.clear();
			for (const auto& item : old)
				items.push_back({ { item.size.x(), item.size.y() }, item.resize });
		};

		const bool isColumn = below(2) == 0;
		const float total = number(1500);
		const float thickness = number(500);
		const float place = number(900);
		const float start = !isColumn && below(2) == 0 ? 10.0f : 0.0f;
		update();
		const float share = es_menu_row_share({ items.data(), items.size() }, isColumn, total);
		isColumn ? OldMenus::tabSize(old, total) : OldMenus::listSize(old, total);
		for (const auto& item : old)
			check(!item.resize || (isColumn ? item.size.y() : item.size.x()) == share, "length of an item");

		update();
		isColumn ? OldMenus::tabPosition(old, thickness, place) : OldMenus::listPosition(old, start, thickness, place);
		float places[6][2];
		es_menu_row_place({ items.data(), items.size() }, isColumn, start, place, thickness, places);
		for (size_t i = 0; i < old.size(); ++i)
			check(old[i].pos == Vector2f(places[i][0], places[i][1]), "place of an item");

		std::vector<bool> selectable(below(9));
		std::vector<EsMenuRow> menu;
		for (size_t i = 0; i < selectable.size(); ++i)
		{
			selectable[i] = below(2) == 0;
			menu.push_back({ selectable[i] });
		}
		for (int i = 0; i < 6; ++i)
		{
			const int cursor = below(12) - 1;
			const int by = below(3) - 1;
			const int current = below(9);
			check(OldMenus::beforeScroll(selectable, cursor, by, current) == es_menu_selectable({ menu.data(), menu.size() }, cursor, by, current), "row that can be selected");
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; ++i)
	{
		tables();
		rows();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
