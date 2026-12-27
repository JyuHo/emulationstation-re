// Compares the windows of RetroAchievements in Rust with the C++ code they replaced: GuiRetroAchievements.cpp and
// GuiGameAchievements.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

#include <algorithm>
#include <cstdio>
#include <random>
#include <string>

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

	float maximum(float a, float b)
	{
		return (a > b) ? a : b;
	}

	void checkRow(int screenWidth, int screenHeight)
	{
		const float textHeight = size(150);
		const float subHeight = size(100);
		const EsAchievementsRow now = es_achievements_row(static_cast<float>(screenWidth), static_cast<float>(screenHeight), textHeight, subHeight);

		const float WINDOW_WIDTH = std::min(screenHeight * 1.125f, screenWidth * 0.90f);
		const double IMAGESIZE = screenHeight * (48.0 / 720.0);
		const double IMAGESPACER = screenHeight * (10.0 / 720.0);
		const int height = maximum(IMAGESIZE + IMAGESPACER, textHeight + subHeight);
		const float hTxt = textHeight / height;
		const float hSub = subHeight / height;
		const float topPadding = maximum(0.0f, (height - textHeight - subHeight) / height / 2.0f);
		check(now.height == height && now.lines[0] == topPadding && now.lines[1] == hTxt && now.lines[2] == hSub &&
		        now.lines[3] == maximum(0.0f, 1.0f - topPadding - hTxt - hSub),
		    "the lines of a row");
		check(now.columns[0] == static_cast<float>((height - IMAGESPACER) / WINDOW_WIDTH) && now.columns[1] == static_cast<float>(IMAGESPACER / WINDOW_WIDTH) &&
		        now.picture == static_cast<float>(height - IMAGESPACER),
		    "the picture of a row");
	}

	void checkBar(int screenHeight)
	{
		const float mSize[2] = { size(2000), size(200) };
		const int mMax = below(300);
		const int mValueSoftCore = below(mMax + 1);
		const int mValueHardCore = below(mMax + 1);
		const EsAchievementsBar now = es_achievements_bar(mSize[0], mSize[1], static_cast<float>(screenHeight), { mValueSoftCore, mValueHardCore, mMax });

		const float height = screenHeight * 0.008f;
		const int padding = mSize[0] * 0.1f;
		const int w = mSize[0] - 2.0 * padding;
		check(now.x == padding && now.y == mSize[1] / 2.0f - 1.5f * height && now.width == w && now.height == height, "the bar");

		int softcore = 0;
		int hardcore = 0;
		if (mMax > 0)
		{
			if (mValueSoftCore > 0 && mValueSoftCore > mValueHardCore)
				softcore = (w * mValueSoftCore) / mMax;
			if (mValueHardCore > 0)
				hardcore = (w * mValueHardCore) / mMax;
		}
		check(now.softcore == softcore && now.hardcore == hardcore, "the colors of the bar");

		const float textPadding = mSize[0] * 0.1f;
		check(now.textX == textPadding && now.textY == (mSize[1] + height) / 2.0f && now.textWidth == mSize[0] - 2.0f * textPadding, "the text of the bar");

		const int percent = mMax == 0 ? 0 : static_cast<int>(mValueSoftCore * 100.0f / mMax + 0.5);
		check(es_achievements_percent({ mValueSoftCore, mValueHardCore, mMax }) == percent, "the percent");
	}

	void checkSummary()
	{
		const float w = size(2000);
		const float lh = size(80);
		const float letter = size(60);
		const float labelsWidth = size(900);
		const float valuesWidth = size(300);
		const EsAchievementsPlaces now = es_achievements_summary({ w, lh, letter, labelsWidth, valuesWidth });

		const float x = w * 0.05f;
		const float dot = letter * 0.6f;
		const float valuesRight = maximum(w * 0.43f, x + dot * 4.0f + labelsWidth + valuesWidth);
		const float barLeft = maximum(w * 0.48f, valuesRight + dot * 2.0f);
		check(now.dot == dot && now.dotsX == x && now.dotsY[0] == (lh - dot) / 2.0f && now.dotsY[1] == lh + (lh - dot) / 2.0f, "the dots");
		check(now.labelsX == x + dot * 2.0f && now.valuesX == valuesRight - valuesWidth, "the texts");
		check(now.barX == barLeft && now.barY == lh * 0.5f && now.barWidth == w * 0.8f - barLeft, "the bar of the summary");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 1000000; ++i)
	{
		checkRow(320 + below(4000), 200 + below(2200));
		checkBar(200 + below(2200));
		checkSummary();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
