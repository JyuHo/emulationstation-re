// Compares the groups of the grids of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldGridGroups.h"

#include "es_rust.h"

#include "utils/RustTexts.h"

#include <cstdio>
#include <memory>
#include <random>

using Utils::RustText::view;
using Utils::RustText::views;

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

	std::string label()
	{
		static const char* const LABELS[] = { "a", "A", "b", "B", "favorites", "Favorites", "other", "", "é", "É", "a b", "ab", "10" };
		return LABELS[below(13)];
	}

	std::string value(bool isNumber)
	{
		static const char* const NUMBERS[] = { "0", "-3", "+5", ".5", "1.10", "1.5", "007", "7", "12", "1e2", "0x1F", "" };
		if (isNumber)
			return NUMBERS[below(12)];

		// A number among texts is always a whole one: with decimals or 0x too, C++ had no real order
		static const char* const PIECES[] = { "a", "A", "z", " ", "é", "0", "00", "2", "10", "19", "y" };
		std::string text;
		for (int i = below(5); i > 0; --i)
			text += PIECES[below(11)];
		return text;
	}

	void order()
	{
		OldGridGroups::Order old;
		old.grouped = below(3) != 0;
		old.mGroupSortByLabel = below(3) != 0;
		old.hasSort = below(3) != 0;
		old.mSortDescending = below(2) == 0;
		for (int i = below(4); i > 0; --i)
			old.mGroupsAtStart.push_back(label());
		for (int i = below(4); i > 0; --i)
			old.mGroupsAtEnd.push_back(label());

		const bool isNumber = below(2) == 0;
		std::vector<OldGridGroups::Entry> entries(below(20));
		std::vector<int> added(entries.size());
		std::iota(added.begin(), added.end(), 0);
		if (below(2) == 0)
			std::shuffle(added.begin(), added.end(), generator);
		std::vector<EsGridTile> tiles;
		for (size_t i = 0; i < entries.size(); ++i)
			entries[i] = { label(), value(isNumber), added[i] };
		for (const auto& entry : entries)
			tiles.push_back({ view(entry.group), view(entry.value), entry.sourceIndex });

		const auto first = views(old.mGroupsAtStart);
		const auto last = views(old.mGroupsAtEnd);
		const EsGridOrder rules = { old.grouped, old.mGroupSortByLabel, { first.data(), first.size() }, { last.data(), last.size() }, old.hasSort, old.mSortDescending };
		const std::vector<int> expected = old.arrange(entries);
		std::vector<int> sorted(entries.size());
		const bool isChanged = es_grid_sort({ tiles.data(), tiles.size() }, &rules, sorted.data());
		check(isChanged != std::is_sorted(expected.begin(), expected.end()), "whether the order changes");
		check(!isChanged || expected == sorted, "order of the tiles");
	}

	void same(const OldGridGroups::Groups& old, const EsGroups* groups)
	{
		for (size_t i = 0; i < old.mGroups.size(); ++i)
		{
			EsText label;
			const EsGroup group = es_groups_get(groups, i, &label);
			const auto& expected = old.mGroups[i];
			check(Utils::RustText::text(label) == expected.label && group.first == expected.firstIndex && group.count == expected.count, "tiles of a group");
			check(group.top == expected.y, "place of a title");
			check(group.column == expected.scrollCol && group.scroll == expected.scrollX, "scroll of a band");
		}
	}

	void groups()
	{
		std::unique_ptr<EsGroups, void (*)(EsGroups*)> groups{ es_groups_new(), es_groups_close };
		OldGridGroups::Groups old;
		old.bands = below(2) == 0;
		int cursor = 0;

		for (int turn = 0; turn < 3; ++turn)
		{
			old.mTileSize = Vector2f(20.0f + number(300), 20.0f + number(300));
			old.mMargin = Vector2f(number(30), number(30));
			old.columns = below(8);
			old.mGroupHeaderHeight = number(60);
			old.mGroupSpacing = number(30);
			const float height = 100.0f + number(1000);
			const float width = 100.0f + number(1800);

			std::vector<std::string> labels;
			const int count = below(6);
			for (int group = 0; group < count; ++group)
				labels.insert(labels.end(), 1 + below(12), std::string(1, static_cast<char>('a' + (group + turn) % 6)));
			const auto keys = views(labels);
			const int total = static_cast<int>(labels.size());

			const EsGrid grid = { { old.mTileSize.x(), old.mTileSize.y() }, { old.mMargin.x(), old.mMargin.y() }, { old.columns, 8 }, true, false };
			const EsGroupStyle style = { old.mGroupHeaderHeight, old.mGroupSpacing, old.bands };
			old.computeLayout(labels);
			check(es_groups_arrange(groups.get(), { keys.data(), keys.size() }, &grid, &style) == old.mGroups.size(), "number of groups");
			check(es_groups_length(groups.get()) == old.mTotalHeight, "length");
			same(old, groups.get());
			for (int i = -1; i <= total; ++i)
			{
				float place[2];
				const bool isPlaced = es_groups_place(groups.get(), i, place);
				check(isPlaced == (i >= 0 && i < total), "whether a tile has a place");
				if (isPlaced)
					check(place[0] == old.mCells[i].x() * (old.mTileSize.x() + old.mMargin.x()) && place[1] == old.mRowTop[old.mCells[i].y()], "place of a tile");
			}

			for (int i = 0; i < 12; ++i)
			{
				if (below(6) == 0)
					cursor = below(total + 2) - 1;
				const int by = below(5) - 2;
				if (old.bands && below(2) == 0)
				{
					check(es_groups_in_band(groups.get(), cursor, by) == old.remapBandMove(cursor, 1, by), "move in a band");
					cursor = old.remapBandMove(cursor, 1, by);
				}
				else
				{
					const int next = old.moveByRows(cursor, by);
					check(es_groups_by_rows(groups.get(), cursor, by) == next, "move by rows");
					cursor = next;
				}

				float to = 0;
				float expected = 0;
				int32_t band = -1;
				const int moved = old.scrollBandToCursor(cursor, expected);
				check(es_groups_show(groups.get(), cursor, &band, &to) == (moved >= 0) && band == moved, "band to move");
				if (moved >= 0)
				{
					check(to == expected, "where a band goes");
					old.stopOthers(moved);
					es_groups_stop_others(groups.get(), moved);
					const float scroll = below(2) == 0 ? to : to / 2.0f;
					old.mGroups[moved].scrollX = scroll;
					es_groups_scroll_to(groups.get(), moved, scroll);
				}

				if (below(8) == 0)
				{
					const float camera = number(2000);
					old.mGroupCamera = camera;
					es_groups_set_camera(groups.get(), camera);
				}
				const float camera = old.follow(cursor, height);
				check(es_groups_follow(groups.get(), cursor, height) == camera, "where the grid goes");
				int32_t range[2];
				es_groups_range(groups.get(), camera, height, range);
				check(old.getVisibleRange(camera, height) == Vector2i(range[0], range[1]), "tiles to prepare");

				const float top = number(3000) - 100.0f;
				check(es_groups_band_at(groups.get(), top) == old.bandAt(top), "band at a height");
				check(es_groups_scroll_at(groups.get(), top) == old.getBandScrollX(top), "scroll at a height");
				const int tile = below(total + 2) - 1;
				check(es_groups_is_near(groups.get(), tile, width) == old.isInBandWindow(tile, width), "whether a tile is near");

				if (old.bands && below(3) == 0)
				{
					const int drag = below(8) - 1;
					const int pixels = below(900) - 450;
					old.dragBand(drag, pixels);
					es_groups_drag(groups.get(), drag, pixels);
					same(old, groups.get());
					int32_t after = cursor;
					const bool isDropped = old.endBandDrag(drag, expected, cursor);
					check(es_groups_drop(groups.get(), drag, &to, &after) == isDropped && after == cursor, "tile once a band is dropped");
					check(!isDropped || to == expected, "band once it is dropped");
				}
				same(old, groups.get());
			}
		}
	}

	void slides()
	{
		const float from = number(3000);
		const float to = number(3000);
		const float time = static_cast<float>(below(1100)) / 1000.0f;
		const float t = time - 1;
		const float pct = Math::lerp(0, 1, t * t * t + 1);
		const float expected = to * pct + from * (1.0 - pct);
		check(es_grid_slide(from, to, time) == expected, "place during a scroll");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 60000; ++i)
	{
		order();
		groups();
		slides();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
