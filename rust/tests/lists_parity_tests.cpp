// Compares how the lists and the carousels move in Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldLists.h"

#include "utils/RustText.h"
#include "es_rust.h"

#include <cstdio>
#include <random>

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
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	// As IList does it now
	void move(EsListScroll& scroll, int& cursor, int count, EsListEnds ends)
	{
		if (scroll.velocity != 0 && count >= 2)
			cursor = es_list_go(&scroll, cursor, scroll.velocity, count, ends);
	}

	void lists()
	{
		static const int STEPS[] = { 1, -1, 1, -1, 10, -10, 6, -6, 0 };
		OldLists::List old;
		old.size = below(5) == 0 ? below(3) : below(60);
		old.style = below(2);
		old.loop = below(3);
		old.mCursor = old.size > 0 ? below(old.size) : 0;
		EsListScroll now = {};
		int cursor = old.mCursor;
		const auto style = static_cast<EsListStyle>(old.style);
		const auto ends = static_cast<EsListEnds>(old.loop);

		for (int i = 0; i < 60; ++i)
		{
			if (below(20) == 0 || i == 0)
			{
				const int step = STEPS[below(9)];
				old.listInput(step);
				const bool stops = step == 0 && now.velocity != 0;
				es_list_start(&now, step);
				if (!stops)
					move(now, cursor, old.size, ends);
			}
			const int elapsed = below(10) == 0 ? below(2000) : below(120);
			old.listUpdate(elapsed);
			for (int moves = es_list_update(&now, elapsed, old.size, style); moves > 0; --moves)
				move(now, cursor, old.size, ends);

			check(old.mCursor == cursor && old.mScrollVelocity == now.velocity && old.mScrollTier == now.tier, "row of a list: " + std::to_string(old.mCursor) + " " + std::to_string(cursor));
			check(old.mScrollTierAccumulator == now.tierTime && old.mScrollCursorAccumulator == now.moveTime && old.mTitleOverlayOpacity == now.letters, "times of a list");
		}
	}

	void rows()
	{
		static const char* const PIECES[] = { "a", "Z", " ", "é", "漢", "🎮", "\xC3", "\x80", "1", "ࠀ" };
		std::string name;
		for (int count = below(5); count > 0; --count)
			name += PIECES[below(10)];
		std::string text;
		es_list_letters(Utils::RustText::view(name), &text, Utils::RustText::append);
		check(OldLists::letters(name) == text, "letters of " + name);

		const EsListRows list = { below(200), below(20) == 0 ? 0.0f : number(90), number(1100) };
		const int cursor = below(list.count + 3);
		const float camera = es_list_camera(&list, cursor);
		check(OldLists::textCamera(list.count, list.seen, cursor, list.height) == camera, "place of a list");
		const int lines = below(2) == 0 ? 0 : below(20);
		const bool isText = below(2) == 0;
		int first = 0;
		int end = 0;
		OldLists::getRowRange(list.count, list.seen, camera, lines, isText, list.height, first, end);
		int32_t range[2];
		es_list_range(&list, camera, lines, isText ? 0 : 2, range);
		check(first == range[0] && end == range[1], "rows of a list");

		std::vector<float> heights;
		for (int count = below(40); count > 0; --count)
			heights.push_back(below(9) == 0 ? 0.0f : number(90));
		const int row = below(static_cast<int>(heights.size()) + 2);
		float start = 0.0f;
		for (int i = 0; i < row && i < static_cast<int>(heights.size()); ++i)
			start += heights[static_cast<size_t>(i)];
		check(OldLists::menuCamera(heights, row, start, list.seen) == es_list_camera_of(heights.data(), heights.size(), static_cast<size_t>(row), start, list.seen), "place of a menu");

		float old = number(900);
		float now = old;
		const int by = below(400) - 200;
		const float total = number(2500);
		const bool moves = OldLists::drag(old, by, total, list.seen);
		check(moves == es_list_drag(&now, by, total, list.seen) && old == now, "list with the mouse");
	}

	void carousels()
	{
		const int count = 1 + below(60);
		const auto size = static_cast<float>(count);
		const float from = number(count);
		const auto to = static_cast<float>(below(count));
		const float end = es_carousel_nearest(from, to, size);
		check(OldLists::nearest(from, to, size) == end, "shortest way");
		const float time = static_cast<float>(below(1201)) / 1000.0f - 0.1f;
		check(OldLists::slide(from, end, size, time) == es_carousel_slide(from, end, size, time), "carousel that moves");
		const bool isForward = below(2) == 0;
		check(OldLists::moveCursorFast(static_cast<int>(to), isForward, count) == es_carousel_ten_further(static_cast<int>(to), isForward, count), "ten further");

		const EsCarouselDrag drag = { below(500) - 250, 1.0f + number(1900), below(9), below(2) == 0 };
		float old = from;
		float now = from;
		const int item = OldLists::dragCarousel(old, drag.by, drag.length, drag.shown, drag.isWheel, count);
		check(item == es_carousel_drag(&drag, &now, count) && old == now, "carousel with the mouse");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 100000; ++i)
	{
		lists();
		rows();
		carousels();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
