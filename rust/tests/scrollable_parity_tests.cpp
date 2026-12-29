// Compares the scrolling container logic, now in Rust, with the C++ ScrollableContainer it replaced
// (reference/OldScrollable.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldScrollable.h"

#include "es_rust_scrollable.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261229);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	bool yes()
	{
		return below(2) == 0;
	}

	bool sameFloat(float a, float b)
	{
		if (std::isnan(a) && std::isnan(b))
			return true;
		return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
	}

	void check(bool same, const char* what)
	{
		if (!same && ++failures <= 12)
			printf("FAILED %s\n", what);
	}

	float coordinate()
	{
		switch (below(8))
		{
		case 0:
			return 0.0f;
		case 1:
			return -static_cast<float>(below(1000));
		case 2:
			return below(2) == 0 ? 1e6f : -1e6f;
		case 3:
			return static_cast<float>(below(100)) / 16.0f;
		default:
			return static_cast<float>(below(8001)) - 4000.0f;
		}
	}

	float childSize()
	{
		switch (below(8))
		{
		case 0:
			return 0.0f;
		case 1:
			return -static_cast<float>(below(500));
		case 2:
			return static_cast<float>(below(7)) + 1.0f / 7.0f;
		case 3:
			return 1e6f + static_cast<float>(below(1000));
		default:
			return static_cast<float>(below(5001)) / 7.0f;
		}
	}

	float viewSize()
	{
		switch (below(8))
		{
		case 0:
			return 0.0f;
		case 1:
			return -static_cast<float>(below(300));
		case 2:
			return static_cast<float>(below(50)) / 7.0f;
		case 3:
			return 100000.0f;
		default:
			return static_cast<float>(below(3001)) / 7.0f;
		}
	}

	int deltaTime()
	{
		switch (below(12))
		{
		case 0:
			return 0;
		case 1:
			return -1 - below(1500);
		case 2:
			return 5850 + below(30);
		case 3:
			return 6000 + below(200);
		case 4:
			return 1 + below(300);
		case 5:
			return 9000 + below(30000);
		default:
			return below(1000);
		}
	}

	std::vector<OldScrollable::Child> makeChildren()
	{
		std::vector<OldScrollable::Child> children;
		if (below(8) == 0)
			return children;

		for (int count = 1 + below(6); count > 0; --count)
		{
			OldScrollable::Child child;
			child.x = coordinate();
			child.y = coordinate();
			child.width = childSize();
			child.height = childSize();
			children.push_back(child);
		}
		return children;
	}

	std::vector<EsScrollableChild> toFfi(const std::vector<OldScrollable::Child>& children)
	{
		std::vector<EsScrollableChild> result;
		result.reserve(children.size());
		for (const OldScrollable::Child& child : children)
			result.push_back({ { child.x, child.y }, { child.width, child.height } });
		return result;
	}

	EsScrollableChildren listOf(const std::vector<EsScrollableChild>& children)
	{
		return { children.data(), children.size() };
	}

	void oneCase()
	{
		OldScrollable::Scrollable old;
		EsScrollable* now = es_scrollable_new();
		std::vector<OldScrollable::Child> children = makeChildren();
		std::vector<EsScrollableChild> ffiChildren = toFfi(children);

		auto compare = [&]()
		{
			float position[2] = {};
			es_scrollable_position(now, position);
			check(sameFloat(old.scrollX, position[0]) && sameFloat(old.scrollY, position[1]), "position");
			check(old.atEnd == es_scrollable_at_end(now), "at end");

			float oldWidth = 0.0f;
			float oldHeight = 0.0f;
			OldScrollable::contentSize(children, oldWidth, oldHeight);
			float content[2] = {};
			es_scrollable_content_size(listOf(ffiChildren), content);
			check(sameFloat(oldWidth, content[0]) && sameFloat(oldHeight, content[1]), "content size");
		};

		compare();
		for (int step = 0, steps = 1 + below(25); step < steps; ++step)
		{
			switch (below(12))
			{
			case 0:
			case 1:
			{
				const bool autoScroll = yes();
				old.setAutoScroll(autoScroll);
				es_scrollable_set_auto_scroll(now, autoScroll);
				break;
			}
			case 2:
				old.reset();
				es_scrollable_reset(now);
				break;
			case 3:
			case 4:
				children = makeChildren();
				ffiChildren = toFfi(children);
				break;
			default:
			{
				const int delta = deltaTime();
				const float width = viewSize();
				const float height = viewSize();
				old.update(delta, width, height, children);

				const float size[2] = { width, height };
				es_scrollable_update(now, delta, size, listOf(ffiChildren));
				break;
			}
			}
			compare();
		}

		es_scrollable_free(now);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 5000; ++i)
		oneCase();

	es_scrollable_free(nullptr);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
