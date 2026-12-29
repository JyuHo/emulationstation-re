// Compares the two-row menu entry logic, now in Rust, with the C++ MultiLineMenuEntry it replaced
// (reference/OldMultiLineMenuEntry.h). Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldMultiLineMenuEntry.h"

#include "es_rust_multi_line_entry.h"
#include "utils/RustText.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <iterator>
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

	void checkLayout(const OldMultiLineMenuEntry::Layout& old, const EsMultiLineLayout& now)
	{
		check(old.isPercent == now.isPercent, "layout kind");
		check(sameFloat(old.heights[0], now.heights[0]), "layout first row");
		check(sameFloat(old.heights[1], now.heights[1]), "layout second row");
		check(sameFloat(old.size[0], now.size[0]) && sameFloat(old.size[1], now.size[1]), "layout size");
	}

	struct FakeText
	{
		float lineHeight = 20.0f;
		float characterWidth = 7.0f;
		int characters = 0;

		float heightFor(float width) const
		{
			if (width <= 0.0f)
				return lineHeight;
			const float textWidth = static_cast<float>(characters) * characterWidth;
			return std::max(1.0f, std::ceil(textWidth / width)) * lineHeight;
		}
	};

	FakeText makeText()
	{
		FakeText text;
		text.lineHeight = static_cast<float>(1 + below(64)) + (below(3) == 0 ? static_cast<float>(below(10)) / 7.0f : 0.0f);
		text.characterWidth = static_cast<float>(1 + below(20)) / 3.0f;
		text.characters = below(400);
		return text;
	}

	float edgeHeight()
	{
		static const float VALUES[] = { 0.0f, -0.0f, 1.0f, -1.0f, 0.5f, -12.5f, 1e5f, 1e-4f, 22.0f, 37.3f };
		return VALUES[below(static_cast<int>(std::size(VALUES)))];
	}

	float initialHeight(const FakeText& text)
	{
		return below(5) == 0 ? edgeHeight() : text.heightFor(100.0f);
	}

	float measuredHeight(const FakeText& text, float width)
	{
		return below(12) == 0 ? edgeHeight() : text.heightFor(width);
	}

	std::string description()
	{
		static const std::vector<std::string> DESCRIPTIONS = {
			"",
			"a",
			"short description",
			"a much longer description that wraps on several lines of the menu entry",
			"é",
			"日本語",
			" ",
			"\n",
			"two\nlines",
			std::string("with\0nul", 8),
		};
		return DESCRIPTIONS[below(static_cast<int>(DESCRIPTIONS.size()))];
	}

	float newWidth()
	{
		switch (below(10))
		{
		case 0:
			return 0.0f;
		case 1:
			return -static_cast<float>(below(100));
		case 2:
			return 0.5f;
		case 3:
			return 1e6f;
		case 4:
			return 1.0f;
		case 5:
			return -0.0f;
		default:
			return 20.0f + static_cast<float>(below(8000)) / 7.0f;
		}
	}

	void oneCase()
	{
		const bool multiLine = yes();
		const std::string initialDescription = description();
		OldMultiLineMenuEntry::Entry old(multiLine, initialDescription);
		EsMultiLine* now = es_multi_line_new(multiLine, !initialDescription.empty());

		FakeText label = makeText();
		FakeText substring = makeText();
		substring.characters = static_cast<int>(initialDescription.size());

		float width = 0.0f;
		float textHeight = initialHeight(label);
		float substringHeight = initialHeight(substring);

		OldMultiLineMenuEntry::Layout oldLayout = old.layout(0.0f, textHeight, substringHeight);
		EsMultiLineLayout layout = {};
		es_multi_line_layout(now, 0.0f, textHeight, substringHeight, &layout);
		checkLayout(oldLayout, layout);

		auto sizeChanged = [&]()
		{
			const bool hasSubstring = below(5) != 0;
			const bool oldBegins = old.beginSizeChange(hasSubstring, width);
			const bool newBegins = es_multi_line_begin_size_change(now, hasSubstring, width);
			check(oldBegins == newBegins, "begin size change");
			if (!oldBegins || !newBegins)
				return;

			textHeight = measuredHeight(label, width);
			substringHeight = measuredHeight(substring, width);

			OldMultiLineMenuEntry::Layout expected = old.layout(width, textHeight, substringHeight);
			EsMultiLineLayout actual = {};
			es_multi_line_layout(now, width, textHeight, substringHeight, &actual);
			checkLayout(expected, actual);

			// setRowHeight() and setSize() call onSizeChanged() again while the guard is set.
			const bool oldAgain = old.beginSizeChange(hasSubstring, width);
			const bool newAgain = es_multi_line_begin_size_change(now, hasSubstring, width);
			check(!oldAgain && !newAgain, "reentrant size change");
			old.endSizeChange();
			es_multi_line_end_size_change(now);
		};

		for (int step = 0, steps = 1 + below(25); step < steps; ++step)
		{
			switch (below(8))
			{
			case 0:
			case 1:
			{
				const std::string next = description();
				old.setDescription(next);
				es_multi_line_set_description(now, Utils::RustText::view(next));
				substring.characters = static_cast<int>(next.size());
				sizeChanged();
				break;
			}
			case 2:
			case 3:
				width = newWidth();
				sizeChanged();
				break;
			case 4:
			{
				const bool hasSubstring = below(5) != 0;
				const bool gained = yes();
				int oldScroll = -1;
				const bool oldSets = old.focus(hasSubstring, gained, oldScroll);
				EsMultiLineScroll newScroll = ES_MULTI_LINE_SCROLL_NONE;
				const bool newSets = es_multi_line_focus(now, hasSubstring, gained, &newScroll);
				check(oldSets == newSets, "focus sets scrolling");
				if (oldSets && newSets)
					check(oldScroll == static_cast<int>(newScroll), "focus scrolling");
				break;
			}
			default:
				sizeChanged();
				break;
			}
		}

		es_multi_line_free(now);
	}
}   // namespace

int main()
{
	for (int i = 0; i < 5000; ++i)
		oneCase();

	es_multi_line_free(nullptr);

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
