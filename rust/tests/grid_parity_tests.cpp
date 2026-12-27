// Compares the measures and the moves of the grids of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "ComponentState.h"
#include "WidgetRecorder.h"
#include "es_rust.h"
#include "reference/OldGrid.h"
#include "reference/OldGridGroups.h"
#include "utils/RustTexts.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <utility>
#include <vector>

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

	// ImageGridComponent, without its tiles
	struct Grids
	{
		OldGrid::Grid old = any();
		OldGridGroups::Groups groups;
		bool hasGroups = false;
		std::vector<std::string> labels;
		int bandAxis = 0;
		int bandStep = 1;
		int lastVisible[2] = { -1, -1 };
		float zoom = 1.0f;

		struct Slide
		{
			bool isOn = false;
			int band = 0;
			float from = 0;
			float to = 0;

			float at(float time) const
			{
				const float t = time - 1;
				const float pct = Math::lerp(0, 1, t * t * t + 1);
				return to * pct + from * (1.0 - pct);
			}
		};
		Slide slide;
		Slide bandSlide;

		ComponentState now;
		EsGridOptions* options = es_grid_init(now.get());

		EsComponent* rust()
		{
			es_grid_set_items(now.get(), old.entries, old.mCursor);
			return now.get();
		}

		// Returns false for a grid without room for its tiles
		bool start()
		{
			hasGroups = below(3) == 0;
			const bool hasBands = old.bands;
			old.mCenterSelection = static_cast<OldGrid::CenterSelection>(below(3));
			old.mScrollLoop = old.mCenterSelection != OldGrid::NEVER && below(2) == 0;
			old.mLastCursor = -1;
			std::copy_n(&old.mSize.x(), 2, now->place.size);
			*options = { { old.mPadding.x(), old.mPadding.y(), old.mPadding.z(), old.mPadding.w() }, { old.mMargin.x(), old.mMargin.y() }, { old.mTileSize.x(), old.mTileSize.y() },
				{ old.mAutoLayout.x(), old.mAutoLayout.y() }, old.mGroupHeaderHeight, old.mGroupSpacing, static_cast<EsGridCenter>(old.mCenterSelection), old.vertical, old.mScrollLoop, hasGroups, hasBands };
			hasGroups = hasGroups && old.vertical && old.mCenterSelection == OldGrid::NEVER;
			old.bands = hasGroups && hasBands;
			check(es_grid_has_groups(now.get()) == hasGroups, "whether there are groups");

			int32_t shown[2];
			es_grid_measure(now.get(), shown);
			old.calcGridDimension();
			check(old.mGridDimension == Vector2i(shown[0] + (old.vertical ? 0 : 2 * EXTRAITEMS), shown[1] + (old.vertical ? 2 * EXTRAITEMS : 0)), "columns and rows");
			check(old.mTileSize == Vector2f(options->tile[0], options->tile[1]), "size of the tiles");
			if (old.dimScrollable() < 1.0f || old.tileDist() < 1.0f || (old.vertical ? old.mGridDimension.x() : old.mGridDimension.y()) < 1)
				return false;

			old.entries = 1 + (below(4) == 0 ? below(6) : below(400));
			groups.mTileSize = old.mTileSize;
			groups.mMargin = old.mMargin;
			groups.columns = old.mGridDimension.x();
			groups.mGroupHeaderHeight = old.mGroupHeaderHeight;
			groups.mGroupSpacing = old.mGroupSpacing;
			groups.bands = old.bands;
			restart();
			if (hasGroups)
				arrange();
			return true;
		}

		void restart()
		{
			groups.mGroupCamera = 0;
			const int cursor = std::exchange(old.mCursor, 0);
			old.mLastCursor = 0;
			old.mStartPosition = 0;
			old.updateStart();
			old.mCameraOffset = old.camera();
			old.mCursor = cursor;
			slide.isOn = false;   // the old code went on with the old move
			es_grid_restart(rust());
			checkCamera("first tile");
		}

		void arrange()
		{
			const bool isSorted = below(2) == 0;
			const int limit = 1 + below(40);
			labels.clear();
			for (int group = below(6); static_cast<int>(labels.size()) < old.entries; ++group)
				labels.insert(labels.end(), Math::min(1 + below(limit), old.entries - static_cast<int>(labels.size())), std::to_string(group));
			if (isSorted)
			{
				groups.mGroupCamera = 0;
				old.mCameraOffset = 0;
				slide.isOn = false;
			}
			groups.computeLayout(labels);
			bandSlide.isOn = false;   // the old code went on with the old move, even in another band
			old.mTotalHeight = groups.mTotalHeight;
			moveBand(false);
			if (isSorted)
				old.mCameraOffset = follow();

			const auto keys = Utils::RustText::views(labels);
			check(es_grid_arrange(rust(), { keys.data(), keys.size() }, isSorted) == groups.mGroups.size(), "number of groups");
			checkCamera("groups");
		}

		float follow()
		{
			return groups.follow(old.mCursor, old.mSize.y() - old.mPadding.y() - old.mPadding.w());
		}

		EsGridMove moveBand(bool animate)
		{
			float to = 0;
			const int band = groups.scrollBandToCursor(old.mCursor, to);
			return band >= 0 ? animateBandTo(band, to, animate) : ES_GRID_STAYS;
		}

		EsGridMove animateBandTo(int band, float to, bool animate)
		{
			groups.stopOthers(band);
			const float from = groups.mGroups[band].scrollX;
			if (!animate || from == to)
			{
				groups.mGroups[band].scrollX = to;
				bandSlide.isOn = false;   // the old code went on with the old move
				return ES_GRID_MOVED;
			}
			if (bandSlide.isOn)
				groups.mGroups[bandSlide.band].scrollX = bandSlide.to;
			bandSlide = { true, band, from, to };
			return ES_GRID_SLIDES;
		}

		// ImageGridComponent::onCursorChanged
		void select(int cursor)
		{
			const bool animations = below(4) != 0;
			const bool isFirst = below(12) == 0;
			old.mLastCursor = isFirst ? -1 : (below(12) == 0 ? -9999 : old.mCursor);
			old.mCursor = cursor;
			const int last = old.mLastCursor;
			if (below(12) == 0 && old.mCenterSelection != OldGrid::NEVER)
			{
				old.mStartPosition = -9999;
				es_grid_realign(now.get());
			}

			bool direction = old.mCursor >= last;
			bool isScrollLooping = false;
			if (old.mScrollLoop && (direction ? old.mCursor - last : last - old.mCursor) == old.entries - 1)
			{
				direction = !direction;
				isScrollLooping = true;
			}

			es_grid_select(rust(), last);
			const auto oldStart = old.mStartPosition;
			old.updateStart();
			float newCamera = old.mCameraOffset;
			if (hasGroups)
				newCamera = follow();
			else if (old.mStartPosition != oldStart)
				newCamera = old.camera();
			const bool isBand = last >= 0 && animations;
			const EsGridMove band = old.bands ? moveBand(isBand) : ES_GRID_STAYS;
			check(es_grid_aim_band(now.get(), isBand) == band, "band to move");

			if (last == -1)
			{
				if (old.mCameraOffset != newCamera)
					slide.isOn = false;   // the old code went on with the old move
				old.mCameraOffset = newCamera;
				es_grid_aim(now.get(), false);
				checkCamera("jump");
				return;
			}
			if (isScrollLooping && animations)
				old.mCameraOffset += direction ? -old.turn() : old.turn();
			const EsGridMove move = es_grid_aim(now.get(), animations);
			if (newCamera == old.mCameraOffset)
				check(move == (isScrollLooping && old.turn() != 0 ? ES_GRID_MOVED : ES_GRID_STAYS), "nothing to move");
			else if (animations)
			{
				const Slide next = { true, 0, old.mCameraOffset, newCamera };
				if (slide.isOn)
					old.mCameraOffset = slide.to;
				slide = next;
				check(move == ES_GRID_SLIDES, "an animation");
			}
			else
			{
				old.mCameraOffset = newCamera;
				slide.isOn = false;
				check(move == ES_GRID_MOVED, "no animation");
			}
			checkCamera("the selected tile");
		}

		void pass()
		{
			const float time = below(3) == 0 ? 1.0f : static_cast<float>(below(1000)) / 1000.0f;
			es_grid_go(now.get(), time);
			es_grid_go_band(now.get(), time);
			if (slide.isOn)
				old.mCameraOffset = slide.at(time);
			if (bandSlide.isOn)
				groups.mGroups[bandSlide.band].scrollX = bandSlide.at(time);
			if (time == 1.0f)
				slide.isOn = bandSlide.isOn = false;
			checkCamera("an animation");
		}

		// ImageGridComponent::input
		void key()
		{
			const auto key = static_cast<EsGridKey>(below(6));
			const int page = static_cast<int>(old.dimScrollable());
			const int idx = old.vertical ? 0 : 1;
			int dir[2] = { 0, 0 };
			if (key == ES_GRID_UP || key == ES_GRID_DOWN)
				dir[1 ^ idx] = key == ES_GRID_UP ? -1 : 1;
			else if (key == ES_GRID_LEFT || key == ES_GRID_RIGHT)
				dir[0 ^ idx] = key == ES_GRID_LEFT ? -1 : 1;
			else
				dir[1] = key == ES_GRID_PAGE_UP ? -page : page;

			int amount = 0;
			if (old.bands)
			{
				bandAxis = dir[1] != 0 ? 2 : 1;
				const int by = dir[1] != 0 ? dir[1] : dir[0];
				bandStep = Math::max(1, std::abs(by));
				amount = by < 0 ? -1 : 1;
			}
			else if (hasGroups)
				amount = dir[1] != 0 ? groups.moveByRows(old.mCursor, dir[1]) - old.mCursor : dir[0];
			else
				amount = dir[0] + dir[1] * (old.vertical ? old.mGridDimension.x() : old.mGridDimension.y());
			check(es_grid_press_key(rust(), key) == amount, "a key");
			if (below(6) == 0)
			{
				es_grid_release_keys(now.get());
				bandAxis = 0;
			}

			// The list moves, then the grid changes this move
			const int last = below(10) == 0 ? -1 : old.mCursor;
			int cursor = Math::max(0, Math::min(old.mCursor + amount, old.entries - 1));
			const int before = std::exchange(old.mCursor, cursor);
			const int step = es_grid_step(rust(), last);
			old.mCursor = before;
			if (old.bands && bandAxis != 0 && last >= 0 && std::abs(cursor - last) == 1)
				cursor = groups.remapBandMove(last, bandAxis, (cursor - last) * bandStep);
			check(step == cursor, "the tile after a key");
			select(cursor);
		}

		void wheel()
		{
			const int lines = below(5) - 2;
			int item = old.wheel(-lines);
			if (hasGroups)
				item = Math::max(0, Math::min(groups.moveByRows(old.mCursor, lines), old.entries - 1));
			const bool isOther = item != old.mCursor && item >= 0 && item < old.entries;
			check(es_grid_wheel(rust(), lines) == (isOther ? item : -1), "the wheel");
		}

		int middle() const
		{
			const int item = old.middle();
			return old.mCenterSelection != OldGrid::NEVER && item != old.mCursor && item >= 0 && item < old.entries ? item : -1;
		}

		// ImageGridComponent::onMouseClick and onMouseMove
		void mouse()
		{
			int pressed[2] = { below(1000), below(700) };
			const int item = below(3) == 0 ? -1 : old.mCursor;
			int band = -1;
			if (old.bands)
				band = groups.bandAt((pressed[1] - 20) / (zoom > 0 ? zoom : 1.0f) + old.mCameraOffset - old.mPadding.y());
			es_grid_press(rust(), pressed[0], pressed[1], item, true);
			int held = 0;
			int axis = 0;
			bool isDragging = false;
			bool isPressed = true;
			for (int moves = below(4); moves > 0; --moves)
			{
				const int elapsed = below(5) == 0 ? 1000 : below(300);
				held = held >= 0 ? held + elapsed : held;
				const bool isLong = held >= 1000;
				check(es_grid_hold(now.get(), elapsed) == isLong, "a long click");
				if (isLong)
				{
					held = -1;
					isPressed = false;
				}

				const int range = below(3) == 0 ? 20 : 900;
				const int to[2] = { Math::max(0, pressed[0] + below(range) - range / 2), Math::max(0, pressed[1] + below(range) - range / 2) };
				const EsGridDragged dragged = es_grid_drag(rust(), to[0], to[1]);
				const int dx = pressed[0] - to[0];
				const int dy = pressed[1] - to[1];
				if (!isPressed || (old.bands && axis == 0 && std::abs(dx) < 8 && std::abs(dy) < 8))
				{
					check(dragged == ES_GRID_DRAGS_NOTHING, "no move");
					continue;
				}
				if (old.bands && axis == 0)
					axis = std::abs(dx) > std::abs(dy) ? 1 : 2;
				isDragging = true;
				held = -1;
				std::copy_n(to, 2, pressed);
				if (axis == 1)
				{
					check(dragged == ES_GRID_DRAGS_BAND, "a band with the mouse");
					bandSlide.isOn = false;
					groups.dragBand(band, dx);
				}
				else
				{
					check(dragged == ES_GRID_DRAGS_ALL, "the grid with the mouse");
					slide.isOn = false;   // the old code went on with the old move
					old.drag(old.vertical ? dy : dx);
					groups.mGroupCamera = old.mCameraOffset;
				}
				checkCamera("the mouse");
				check(es_grid_middle(rust()) == middle(), "the tile in the middle");
			}

			const EsGridReleased released = es_grid_release(rust());
			int cursor = old.mCursor;
			float to = 0;
			if (axis == 1 && isPressed && groups.endBandDrag(band, to, cursor))
				check(es_grid_aim_band(now.get(), true) == animateBandTo(band, to, true), "band once it is dropped");
			check(released.cursor == cursor, "the tile once the mouse is released");
			check(released.clicked == (isPressed && !isDragging ? item : -1), "a click");
			check(es_grid_release(rust()).clicked == -1 && !es_grid_hold(now.get(), 2000), "the button once it is released");
		}

		void checkCamera(const std::string& what)
		{
			check(es_grid_camera(now.get()) == old.mCameraOffset, "camera: " + what);
			for (size_t i = 0; hasGroups && i < groups.mGroups.size(); ++i)
			{
				EsText label;
				const EsGridGroup group = es_grid_group(now.get(), i, &label);
				const auto& expected = groups.mGroups[i];
				check(Utils::RustText::text(label) == expected.label && group.first == expected.firstIndex && group.count == expected.count && group.top == expected.y, "a group: " + what);
				check(group.column == expected.scrollCol && group.scroll == expected.scrollX, "scroll of a band: " + what);
			}
		}

		// ImageGridComponent::ensureVisibleTileExist
		void tiles()
		{
			std::vector<EsGridNeeded> needed;
			es_grid_prepare(rust(), &needed, [](void* out, const EsGridNeeded* tile)
			    { static_cast<std::vector<EsGridNeeded>*>(out)->push_back(*tile); });

			const int count = old.entries;
			const Vector2i range = hasGroups ? groups.getVisibleRange(old.mCameraOffset, old.mSize.y()) : old.getVisibleRange();
			const int start = Math::max(range.x(), 0);
			const int end = Math::min(range.y(), count - 1);
			if (!hasGroups)
				old.mTotalHeight = old.totalHeight();
			check(es_grid_length(now.get()) == old.mTotalHeight, "length");

			int from = Math::min(range.x(), 0);
			int to = Math::max(range.y(), count);
			if (!old.mScrollLoop)
			{
				from = lastVisible[0] >= 0 ? Math::min(start, lastVisible[0]) : 0;
				to = lastVisible[0] >= 0 ? Math::max(end, lastVisible[1]) : count - 1;
				from = Math::max(0, Math::min(from, count - 1));
				to = Math::max(0, Math::min(to, count - 1)) + 1;
				lastVisible[0] = start;
				lastVisible[1] = end;
			}
			size_t next = 0;
			for (int place = from; place < to; ++place)
			{
				const int item = old.mScrollLoop ? old.looped(place) : place;
				if (item < 0)
					continue;
				if (next >= needed.size())
				{
					check(false, "a tile that is missing");
					return;
				}
				const EsGridNeeded& tile = needed[next++];
				EsGridNeed need = ES_GRID_HIDDEN;
				if (old.mScrollLoop ? place >= range.x() && place <= range.y() : item >= start && item <= end && (!old.bands || groups.isInBandWindow(item, old.mSize.x())))
					need = (old.mScrollLoop && item < start) || item > end ? ES_GRID_TWICE : ES_GRID_SHOWN;
				check(tile.item == item && tile.place == place && tile.need == need, "what a tile needs");
				// C++ gave any place to those that were a whole turn before the start
				if (place > -count)
					checkPlace(place);
			}
			check(next == needed.size(), "the number of tiles");
		}

		// ImageGridComponent::createTile and getBandScrollX
		void checkPlace(int place)
		{
			Vector2f start = old.mTileSize / 2;
			start += Vector2f(old.mPadding.x(), old.mPadding.y());
			const Vector2f distance = old.mTileSize + old.mMargin;
			const Vector2i cell = old.cell(place);
			Vector2f expected(cell.x() * distance.x() + start.x(), cell.y() * distance.y() + start.y());
			if (hasGroups)
				expected = Vector2f(groups.mCells[place].x() * distance.x() + start.x(), groups.mRowTop[groups.mCells[place].y()] + start.y());
			float middle[2];
			es_grid_place(now.get(), place, middle);
			check(expected == Vector2f(middle[0], middle[1]), "place of a tile");
			check(es_grid_band_scroll(now.get(), middle[1]) == (old.bands ? groups.getBandScrollX(middle[1] - old.mTileSize.y() / 2 - old.mPadding.y()) : 0.0f), "the band of a tile");
		}

		void draw()
		{
			WidgetRecorder recorder;
			recorder.isOnScreen = below(6) != 0;
			const float scale = below(2) == 0 ? 1.0f : 0.5f + number(2);
			now->place.scaleOrigin[0] = now->place.scaleOrigin[1] = 0.0f;
			now->place.scale = scale;
			now->isMoved = true;
			recorder.render(rust(), 10.0f, 20.0f);
			std::vector<Drawing> drawings;
			if (recorder.isOnScreen)
			{
				const float height = Math::round(old.mSize.y() * scale);
				zoom = height / old.mSize.y();
				float shown = height;
				if (old.mAutoLayout == Vector2f::Zero() && old.mLastRowPartial)
					shown = static_cast<float>(static_cast<int>((old.mTileSize + old.mMargin).y() * (old.mGridDimension.y() - 2 * EXTRAITEMS)));
				drawings.push_back({ '[', { 10.0f, 20.0f, Math::round(old.mSize.x() * scale), shown }, {} });
				drawings.push_back({ 'c', { 10.0f, 20.0f }, {} });
				drawings.push_back({ ']', {}, {} });
			}
			check(drawings == recorder.drawings, "the drawing");

			std::vector<size_t> titles;
			es_grid_titles(now.get(), &titles, [](void* out, size_t group)
			    { static_cast<std::vector<size_t>*>(out)->push_back(group); });
			std::vector<size_t> expected;
			for (size_t i = 0; hasGroups && i < groups.mGroups.size(); ++i)
			{
				const float top = groups.mGroups[i].y + old.mPadding.y();
				if (!(top + old.mGroupHeaderHeight < old.mCameraOffset || top > old.mCameraOffset + old.mSize.y()))
					expected.push_back(i);
			}
			check(titles == expected, "the titles on the screen");
		}
	};

	void grids()
	{
		Grids grids;
		if (!grids.start())
			return;

		for (int i = 0; i < 12; ++i)
		{
			const int change = below(10);
			if (change < 4)
				grids.key();
			else if (change < 6)
				grids.pass();
			else if (change == 6)
				grids.select(below(grids.old.entries));
			else if (change == 7)
				grids.mouse();
			else if (change == 8)
				grids.wheel();
			else if (grids.hasGroups)
				grids.arrange();
			else
				grids.restart();
			grids.tiles();
			grids.draw();
		}
	}
}   // namespace

int main()
{
	for (int i = 0; i < 25000; ++i)
		grids();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
