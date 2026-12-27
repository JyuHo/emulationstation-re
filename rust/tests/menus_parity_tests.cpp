// Compares the tables and the menus of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldMenus.h"

#include "ComponentState.h"
#include "WidgetRecorder.h"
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

	void lengths(std::vector<OldMenus::SizeInfo>& old, EsComponent* now, EsTableSide side, int count)
	{
		for (int i = 0; i < count; ++i)
		{
			const bool isPixels = below(3) == 0;
			const float value = below(3) == 0 ? 0.0f : (isPixels ? number(200) : number(1));
			old.push_back({ value, isPixels });
			es_table_set_length(now, side, i, { value, isPixels });
		}
	}

	struct Tables
	{
		OldMenus::Table old;
		std::vector<unsigned int> borders;
		std::vector<int> updates;
		ComponentState now;

		Tables()
		{
			old.mGridSize = Vector2i(1 + below(5), 1 + below(6));
			old.mSize = Vector2f(number(1900), number(1000));
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			const int32_t count[] = { old.mGridSize.x(), old.mGridSize.y() };
			es_table_init(now.get(), count);
			lengths(old.mColWidths, now.get(), ES_TABLE_COLUMN, count[0]);
			lengths(old.mRowHeights, now.get(), ES_TABLE_ROW, count[1]);
			const int index = below(8) - 1;
			check(old.getColWidth(index) == es_table_length(now.get(), ES_TABLE_COLUMN, index), "width of a column");
			check(old.getRowHeight(index) == es_table_length(now.get(), ES_TABLE_ROW, index), "height of a row");
		}

		bool isOnCell() const
		{
			const auto* cell = old.getCellAt(old.mCursor.x(), old.mCursor.y());
			return cell != nullptr && cell->canFocus;
		}

		void checkCursor(const std::string& what)
		{
			int32_t cursor[2];
			es_table_cursor(now.get(), cursor);
			check(old.mCursor == Vector2i(cursor[0], cursor[1]) && isOnCell() == es_table_is_on_cell(now.get()), what);
		}

		void add()
		{
			// Some are out of the table or on others
			const OldMenus::Entry entry = { Vector2i(below(old.mGridSize.x()), below(old.mGridSize.y())), Vector2i(1 + below(3), 1 + below(3)), below(3) != 0 };
			old.mCells.push_back(entry);
			borders.push_back(below(16));
			updates.push_back(below(3));
			const bool isTaken = !isOnCell() && entry.canFocus;
			if (isTaken)
				old.mCursor = entry.pos;

			const EsCell cell = { { entry.pos.x(), entry.pos.y() }, { entry.dim.x(), entry.dim.y() }, entry.canFocus };
			check(es_table_add(now.get(), &cell, borders.back(), static_cast<uint8_t>(updates.back())) == isTaken, "taking the focus");
			checkCursor("cursor after a new cell");
		}

		void remove()
		{
			if (old.mCells.empty())
				return;

			const int index = below(static_cast<int>(old.mCells.size()));
			old.mCells.erase(old.mCells.begin() + index);
			borders.erase(borders.begin() + index);
			updates.erase(updates.begin() + index);
			es_table_remove(now.get(), index);
			checkCursor("cursor after a cell that is gone");
		}

		void move()
		{
			const int step = below(2) == 0 ? 1 : -1;
			const Vector2i by = below(2) == 0 ? Vector2i(step, 0) : Vector2i(0, step);
			if (below(3) == 0)
			{
				old.mCursor = Vector2i(below(old.mGridSize.x()), below(old.mGridSize.y()));
				es_table_set_cursor(now.get(), &old.mCursor.x());
			}

			int32_t place[2];
			const bool isMoved = es_table_next(now.get(), &by.x(), place);
			if (isMoved)
				es_table_set_cursor(now.get(), place);
			check(old.moveCursor(by) == isMoved, "whether there is another cell");
			checkCursor("next cell");

			const auto first = std::find_if(old.mCells.begin(), old.mCells.end(), [](const auto& cell)
			    { return cell.canFocus; });
			const bool isFound = es_table_next(now.get(), nullptr, place);
			check(isFound == (first != old.mCells.end()) && (!isFound || first->pos == Vector2i(place[0], place[1])), "first cell");
		}

		// As ComponentGrid::updateCellComponent
		static void placeInCell(const Vector2f& cellPos, const Vector2f& size)
		{
			const bool isPicture = below(2) == 0;
			const Vector2f origin(number(1), number(1));
			const Vector2f own(number(300), number(300));
			const Vector2f pos = isPicture ? Vector2f(cellPos.x() + size.x() * origin.x(), cellPos.y() + size.y() * origin.y())
			                               : Vector2f(cellPos.x() + (size.x() - own.x()) / 2, cellPos.y() + (size.y() - own.y()) / 2);
			const float area[] = { cellPos.x(), cellPos.y(), size.x(), size.y() };
			float place[2];
			es_table_place(area, &own.x(), isPicture ? &origin.x() : nullptr, place);
			check(pos == Vector2f(place[0], place[1]), "place in a cell");
		}

		void draw()
		{
			const bool isAll = below(4) == 0;
			const unsigned int color = generator();
			std::vector<Drawing> lines;
			const auto* selected = old.getCellAt(old.mCursor.x(), old.mCursor.y());
			for (size_t i = 0; i < old.mCells.size(); ++i)
			{
				const OldMenus::Entry& entry = old.mCells[i];
				Vector2f pos;
				Vector2f dim;
				float area[4];
				old.area(entry, pos, dim);
				es_table_area(now.get(), i, area);
				check(pos == Vector2f(area[0], area[1]) && dim == Vector2f(area[2], area[3]), "area of a cell");
				placeInCell(pos, dim);

				int32_t start[2];
				es_table_start(now.get(), i, start);
				check(entry.pos == Vector2i(start[0], start[1]), "start of a cell");
				check((updates[i] == 0 || (updates[i] == 1 && selected == &entry)) == es_table_is_updated(now.get(), i), "update of a cell");
				for (const auto& line : OldMenus::Table::lines(pos, dim, isAll ? 0xF : borders[i]))
					lines.push_back({ 'l', { line.from.x(), line.from.y(), line.to.x(), line.to.y() }, { color } });
			}

			const Vector2i place(below(old.mGridSize.x()), below(old.mGridSize.y()));
			const auto* cell = old.getCellAt(place.x(), place.y());
			check((cell == nullptr ? -1 : cell - old.mCells.data()) == es_table_find(now.get(), place.x(), place.y()), "cell at a place");

			WidgetRecorder recorder;
			recorder.isOnScreen = below(5) != 0;
			es_table_update_lines(now.get(), color, isAll);
			recorder.render(now.get(), 10.0f, 20.0f);
			std::vector<Drawing> drawings;
			if (recorder.isOnScreen)
				drawings.push_back({ 'c', { 10.0f, 20.0f }, {} });
			if (recorder.isOnScreen && !lines.empty())
			{
				drawings.push_back({ 'm', { 10.0f, 20.0f }, {} });
				drawings.insert(drawings.end(), lines.begin(), lines.end());
			}
			check(drawings == recorder.drawings, "drawing");
		}
	};

	void tables()
	{
		Tables tables;
		for (int i = 0; i < 12; ++i)
		{
			const int change = below(8);
			change == 0 ? tables.remove() : change < 5 ? tables.add()
			                                           : tables.move();
		}
		tables.draw();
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

		std::vector<bool> selectable(1 + below(8));
		std::vector<EsStripRow> menu;
		for (size_t i = 0; i < selectable.size(); ++i)
		{
			selectable[i] = below(2) == 0;
			menu.push_back({ 0.0f, selectable[i], false });
		}
		const ComponentState strip;
		es_strip_init(strip.get(), false);
		for (int i = 0; i < 6; ++i)
		{
			const int cursor = below(12) - 1;
			const int by = below(3) - 1;
			const int current = below(9);
			es_strip_set_rows(strip.get(), { menu.data(), menu.size() }, current);
			check(OldMenus::beforeScroll(selectable, cursor, by, current) == es_strip_selectable(strip.get(), cursor, by), "row that can be selected");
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
