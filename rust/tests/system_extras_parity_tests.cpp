// Compares the extras of the systems in Rust with the C++ code they replaced: SystemViewRenderExtras.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what);
	}

	struct Extra
	{
		std::string value;
		EsExtraKind kind;
		bool isOut;
		bool isStatic;
		bool isBackground;
		bool isWall;
	};

	using Extras = std::vector<Extra>;
	using Shows = std::vector<EsExtraShow>;
	using Values = std::unordered_set<std::string>;

	Extras randomExtras()
	{
		static const std::string values[] = { "", "a.png", "b.png", "c.png", "text" };
		Extras extras;
		for (int i = below(7); i > 0; --i)
			extras.push_back({ values[below(std::size(values))], static_cast<EsExtraKind>(below(3)), below(6) == 0, below(5) == 0, below(4) == 0, false });
		for (Extra& extra : extras)
			extra.isWall = extra.kind == EsExtraKind::Picture && below(4) == 0;
		return extras;
	}

	// The two sets of paths and values of renderExtras(), then what it did with each extra
	void showBefore(const Extras& old, const Extras& cursor, Shows& showOld, Shows& showCursor)
	{
		Values paths;
		Values values;
		for (const Extra& extra : cursor)
		{
			if (extra.isOut || extra.isStatic)
				continue;
			if (extra.kind == EsExtraKind::Picture)
				paths.insert(extra.value);
			else if (extra.kind == EsExtraKind::Text)
				values.insert(extra.value);
		}
		const Values allPaths = paths;
		const Values allValues = values;
		for (const Extra& extra : old)
		{
			if (extra.isOut || extra.isStatic)
				continue;
			if (extra.kind == EsExtraKind::Picture)
				paths.erase(extra.value);
			else if (extra.kind == EsExtraKind::Text)
				values.erase(extra.value);
		}

		for (const Extra& extra : old)
		{
			EsExtraShow show = EsExtraShow::No;
			if (extra.isOut || extra.isStatic)
				show = EsExtraShow::No;
			else if (extra.kind == EsExtraKind::Picture)
			{
				if (allPaths.find(extra.value) == allPaths.cend())
					show = extra.isBackground ? EsExtraShow::Yes : EsExtraShow::Fade;
				else if (extra.isWall)
					show = EsExtraShow::Yes;
			}
			else if (extra.kind == EsExtraKind::Text && allValues.find(extra.value) == allValues.cend())
				show = EsExtraShow::Fade;
			showOld.push_back(show);
		}

		for (const Extra& extra : cursor)
		{
			EsExtraShow show = EsExtraShow::Yes;
			if (extra.isOut)
				show = EsExtraShow::No;
			else if (!extra.isStatic)
			{
				if (extra.kind == EsExtraKind::Picture)
				{
					if (paths.find(extra.value) != paths.cend())
						show = EsExtraShow::FadeAndMove;
					else if (extra.isWall)
						show = EsExtraShow::Fade;
				}
				else if (extra.kind == EsExtraKind::Text && values.find(extra.value) != values.cend())
					show = EsExtraShow::Fade;
			}
			showCursor.push_back(show);
		}
	}

	std::vector<EsExtra> toRust(const Extras& extras)
	{
		std::vector<EsExtra> items;
		for (const Extra& extra : extras)
			items.push_back({ Utils::RustText::view(extra.value), extra.kind, extra.isOut, extra.isStatic, extra.isBackground, extra.isWall });
		return items;
	}

	void checkFade()
	{
		const Extras old = randomExtras();
		const Extras cursor = randomExtras();
		Shows showOld;
		Shows showCursor;
		showBefore(old, cursor, showOld, showCursor);

		const std::vector<EsExtra> oldItems = toRust(old);
		const std::vector<EsExtra> cursorItems = toRust(cursor);
		Shows nowOld(old.size());
		Shows nowCursor(cursor.size());
		es_extras_fade({ oldItems.data(), oldItems.size() }, { cursorItems.data(), cursorItems.size() }, nowOld.data(), nowCursor.data());
		check(nowOld == showOld, "the system that goes");
		check(nowCursor == showCursor, "the system that comes");
	}

	float round(float number)
	{
		return static_cast<float>(static_cast<int>(number + 0.5));
	}

	float place(int size)
	{
		return below(4) == 0 ? static_cast<float>(size * (below(3) - 1)) : static_cast<float>(below(size * 18) - size * 9) / 7.0f;
	}

	void checkArea()
	{
		const int32_t screen[2] = { 320 + below(3000), 240 + below(2000) };
		const float translation[2] = { place(screen[0]), place(screen[1]) };
		const float mSize[2] = { static_cast<float>(screen[0]) + (below(3) == 0 ? 0.4f : 0.0f), static_cast<float>(screen[1]) };
		const bool isHorizontal = below(2) == 0;

		int size[2] = { static_cast<int>(round(mSize[0])), static_cast<int>(round(mSize[1])) };
		const int axis = isHorizontal ? 0 : 1;
		if (translation[axis] >= 0 && translation[axis] <= screen[axis] && translation[axis] + mSize[axis] > screen[axis])
			size[axis] = screen[axis] - translation[axis];
		const int before[4] = { static_cast<int>(round(translation[0])), static_cast<int>(round(translation[1])), size[0], size[1] };

		int32_t area[4];
		es_extras_area(translation, mSize, screen, isHorizontal, area);
		check(std::equal(before, before + 4, area), "the area of a system");

		bool isSeen = true;
		bool popClip = false;
		int part[4] = { area[0], area[1], area[2], area[3] };
		if (translation[0] > screen[0] || translation[1] > screen[1])
			isSeen = false;
		else if (translation[0] < 0)
		{
			const int x = round(size[0] + translation[0]);
			isSeen = popClip = x != 0;
			if (isSeen)
			{
				part[0] = 0;
				part[2] = x;
			}
		}
		else if (translation[1] < 0)
		{
			const int y = round(size[1] + translation[1]);
			isSeen = popClip = y != 0;
			if (isSeen)
			{
				part[1] = 0;
				part[3] = y;
			}
		}

		bool isPart = false;
		check(es_extras_seen(translation, screen, area, &isPart) == isSeen && isPart == popClip, "whether an extra that does not move is seen");
		check(std::equal(part, part + 4, area), "the part that is seen");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 500000; ++i)
	{
		checkFade();
		checkArea();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
