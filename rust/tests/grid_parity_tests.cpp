// Compares the measures and the moves of the grids of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldGrid.h"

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
		return below(2) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	OldGrid::Grid any()
	{
		OldGrid::Grid grid = {};
		grid.mSize = Vector2f(200.0f + number(1800), 200.0f + number(900));
		grid.mMargin = Vector2f(number(40), number(40));
		grid.mTileSize = Vector2f(10.0f + number(400), 10.0f + number(400));
		if (below(2) == 0)
			grid.mAutoLayout = Vector2f(static_cast<float>(1 + below(9)), below(8) == 0 ? 2.5f : static_cast<float>(below(7)));
		if (below(2) == 0)
			grid.mPadding = Vector4f(number(30), number(30), number(30), number(30));
		grid.vertical = below(3) != 0;
		grid.bands = grid.vertical && below(4) == 0;
		grid.mGroupHeaderHeight = number(60);
		grid.mGroupSpacing = number(30);
		return grid;
	}

	void grids()
	{
		OldGrid::Grid old = any();
		const EsGridRequest request = { { old.mSize.x(), old.mSize.y() }, { old.mPadding.x(), old.mPadding.y(), old.mPadding.z(), old.mPadding.w() }, { old.mMargin.x(), old.mMargin.y() },
			{ old.mTileSize.x(), old.mTileSize.y() }, { old.mAutoLayout.x(), old.mAutoLayout.y() }, old.vertical, old.bands, old.mGroupHeaderHeight, old.mGroupSpacing };
		EsGrid grid = es_grid_new(&request);
		old.calcGridDimension();
		check(old.mGridDimension == Vector2i(grid.count[0], grid.count[1]) && old.mLastRowPartial == grid.isCut, "columns and rows");
		check(old.mTileSize == Vector2f(grid.tile[0], grid.tile[1]), "size of the tiles");
		if (old.dimScrollable() < 1.0f || old.tileDist() < 1.0f)
			return;

		old.entries = 1 + (below(4) == 0 ? below(6) : below(400));
		old.mCenterSelection = static_cast<OldGrid::CenterSelection>(below(3));
		old.mScrollLoop = old.mCenterSelection != OldGrid::NEVER && below(2) == 0;
		const auto center = static_cast<EsGridCenter>(old.mCenterSelection);
		old.mTotalHeight = old.totalHeight();
		check(old.mTotalHeight == es_grid_length(&grid, old.entries), "length");
		check(old.turn() == es_grid_turn(&grid, old.entries), "turn");

		for (int i = 0; i < 12; ++i)
		{
			old.mLastCursor = below(20) == 0 ? (below(2) == 0 ? -1 : -9999) : old.mCursor;
			const int steps[] = { 1, -1, static_cast<int>(old.dimOpposite()), -static_cast<int>(old.dimOpposite()) };
			const int next = below(5) == 0 ? below(old.entries) : old.mCursor + steps[below(4)];
			old.mCursor = next < 0 ? old.entries - 1 : (next >= old.entries ? 0 : next);
			if (center != ES_GRID_NEVER && below(20) == 0)
				old.mStartPosition = -9999;
			const int start = es_grid_start(&grid, old.mCursor, old.mLastCursor, old.mStartPosition, old.entries, center, old.mScrollLoop);
			old.updateStart();
			check(old.mStartPosition == start, "start: " + std::to_string(old.mStartPosition) + " " + std::to_string(start));
			check(old.camera() == es_grid_camera(&grid, start), "place of the grid");

			old.mCameraOffset = below(3) == 0 ? number(5000) - 500.0f : old.camera();
			int32_t range[2];
			es_grid_range(&grid, old.mCameraOffset, range);
			check(old.getVisibleRange() == Vector2i(range[0], range[1]), "tiles to prepare");
			check(old.middle() == es_grid_middle(&grid, old.mCameraOffset), "tile in the middle");

			const int by = below(600) - 300;
			const float camera = es_grid_drag(&grid, old.mCameraOffset, by, old.mTotalHeight, center, old.mScrollLoop);
			old.drag(by);
			check(old.mCameraOffset == camera, "grid with the mouse");
			const int turn = below(5) - 2;
			check(old.wheel(turn) == es_grid_wheel(&grid, old.mCursor, -turn, old.entries, old.mScrollLoop), "wheel");

			const int place = below(old.entries * 4) - old.entries * 2;
			check(old.looped(place) == es_grid_looped(&grid, place, old.entries), "tile of a loop");
			// C++ gave any place to those that were a whole turn before the start
			if (place > -old.entries)
			{
				int32_t cell[2];
				es_grid_cell(&grid, place, old.entries, cell);
				check(old.cell(place) == Vector2i(cell[0], cell[1]), "place of a tile");
			}
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; ++i)
		grids();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
