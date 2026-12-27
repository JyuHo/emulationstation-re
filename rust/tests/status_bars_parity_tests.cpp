// Compares the bars at the bottom of the screen in Rust with the C++ code they replaced: HelpComponent.cpp and
// ControllerActivityComponentRender.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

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

	float size(int limit)
	{
		return static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	float roundOld(float number)
	{
		return static_cast<float>(static_cast<int>(number + 0.5));
	}

	// HelpComponent::updateGrid
	void checkHelp()
	{
		const int screen = 320 + below(4000);
		const float ICON_TEXT_SPACING = screen * 0.0042f;
		const float ENTRY_SPACING = ICON_TEXT_SPACING * 2.0f;
		const float clock = below(2) == 0 ? 0.0f : 1.0f + size(300);
		const bool isRtl = below(2) == 0;
		std::vector<EsHelpWidths> prompts(below(9));
		for (EsHelpWidths& prompt : prompts)
			prompt = { size(60), size(400) };

		int maxWidth = screen - ENTRY_SPACING;
		if (clock > 0)
			maxWidth = screen - clock;
		float width = 0;
		size_t count = 0;
		for (const EsHelpWidths& prompt : prompts)
		{
			// The spaces were macros
			width += prompt.icon + prompt.text + screen * 0.0042f + (screen * 0.0042f * 2.0f);
			if (width >= maxWidth)
				break;
			++count;
		}

		std::vector<EsHelpColumns> shown;
		const float widthNow = es_help_place({ prompts.data(), prompts.size() }, static_cast<float>(screen), clock, isRtl, &shown, [](void* out, const EsHelpColumns* prompt)
		    { static_cast<std::vector<EsHelpColumns>*>(out)->push_back(*prompt); });
		check(widthNow == width && shown.size() == count, "the width of the help");
		if (shown.size() != count)
			return;

		for (size_t i = 0; i < count; ++i)
		{
			const size_t n = isRtl ? count - 1 - i : i;
			const EsHelpWidths& item = prompts[n];
			const EsHelpColumns& now = shown[i];
			const size_t col = i * 4;
			const float widths[4] = { (isRtl ? item.text : item.icon) / width, (isRtl ? ENTRY_SPACING : ICON_TEXT_SPACING) / width, (isRtl ? item.icon : item.text) / width, (isRtl ? ICON_TEXT_SPACING : ENTRY_SPACING) / width };
			check(std::equal(widths, widths + 4, now.widths), "the columns of the help");
			check(now.prompt == n && now.icon == (isRtl ? col + 2 : col) && now.text == (isRtl ? col : col + 2), "the place of a prompt");
			// Repaired: the old code did the action of the opposite prompt from right to left
			check(es_help_prompt_at(i, count, isRtl) == static_cast<ptrdiff_t>(n), "the prompt under the mouse");
		}
		check(es_help_prompt_at(count, count, isRtl) == -1, "no prompt under the mouse");
	}

	// ControllerActivityComponent::render
	void checkStatus()
	{
		const float mSize[2] = { size(900), 1.0f + size(60) };
		const float mSpacing = static_cast<float>(below(20));
		const uint8_t side = static_cast<uint8_t>(below(3));
		std::vector<EsStatusItem> items(below(9));
		for (EsStatusItem& item : items)
			item = { below(2) == 0 ? -1.0f : size(80), below(3) != 0 };

		const float szW = mSize[1];
		int itemsWidth = 0;
		for (const EsStatusItem& item : items)
		{
			itemsWidth += szW + mSpacing;
			if (item.text >= 0)
				itemsWidth += item.text + mSpacing;
		}

		float x = 0;
		if (side == 1)
			x = mSize[0] / 2.0f - itemsWidth / 2.0f;
		else if (side == 2)
			x = mSize[0] - itemsWidth;

		std::vector<EsStatusPlace> places;
		es_status_place({ items.data(), items.size() }, mSize, mSpacing, side, &places, [](void* out, const EsStatusPlace* place)
		    { static_cast<std::vector<EsStatusPlace>*>(out)->push_back(*place); });
		check(places.size() == items.size(), "the number of items");
		for (size_t i = 0; i < places.size(); ++i)
		{
			check(places[i].picture == x, "the place of an item");
			if (items[i].hasPicture)
				x += static_cast<int>(szW + mSpacing);
			else
				x += szW + mSpacing;
			check(places[i].text == x, "the place of a text");
			if (items[i].text >= 0)
				x += static_cast<int>(items[i].text) + mSpacing;
		}
	}

	// getTextureSize and renderTexture
	void checkPicture()
	{
		const float mSize[2] = { size(900), size(60) };
		const float textureSize[2] = { static_cast<float>(below(300)), static_cast<float>(below(300)) };
		const float x = size(900);
		float now[4];
		const bool isDrawn = es_status_picture(x, mSize, textureSize, now);

		float sz[2] = { textureSize[0], textureSize[1] };
		if (sz[0] != 0 && sz[1] != 0)
		{
			const float scale[2] = { mSize[0] / sz[0], mSize[1] / sz[1] };
			if (scale[0] < scale[1])
			{
				sz[0] *= scale[0];
				sz[1] = std::min(roundOld(sz[1] * scale[0]), mSize[1]);
			}
			else
			{
				sz[1] = roundOld(sz[1] * scale[1]);
				sz[0] = std::min((sz[1] / textureSize[1]) * textureSize[0], mSize[0]);
			}
		}
		if (sz[0] == 0 || sz[1] == 0 || textureSize[0] == 0 || textureSize[1] == 0)
		{
			check(!isDrawn, "an empty picture");
			return;
		}

		const float top = mSize[1] / 2.0f - sz[1] / 2.0f;
		const float left = x + mSize[1] / 2.0f - sz[0] / 2.0f;
		check(isDrawn && now[0] == left && now[1] == top && now[2] == left + sz[0] && now[3] == sz[1], "a picture");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 500000; ++i)
	{
		checkHelp();
		checkStatus();
		checkPicture();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
