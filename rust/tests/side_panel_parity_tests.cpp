// Compares the panel shown over a game in Rust with the C++ code it replaced: GuiControlCenterLayout.cpp and
// GuiControlCenterSystemInfo.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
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

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	enum Page
	{
		Main,
		SaveStates,
		Shortcuts
	};

	void checkLayout(const EsPanelContent& c)
	{
		const EsPanelLayout now = es_side_panel_layout(&c);

		// relayout()
		const float width = c.screen[0];
		const float height = c.screen[1];
		const float mPad = std::clamp(height * 0.03f, 12.0f, 32.0f);
		const float mPanelW = std::clamp(width * 0.30f, 300.0f, 440.0f);
		const float mPanelH = height;
		const bool main = c.page == Main;

		const float titleH = c.titleFont * 1.35f;
		const float gameH = c.gameFont * 1.30f;
		const float hintH = c.hintFont * (c.hintLines * 1.15f + 0.2f);
		const float mHeaderH = mPad + titleH + (c.hasGame ? gameH : 0.0f) + mPad * 0.55f;
		const float mFooterH = mPad * 0.55f + hintH + mPad * 0.75f;
		check(now.padding == mPad && now.width == mPanelW && now.titleHeight == titleH && now.gameHeight == gameH && now.hintHeight == hintH &&
		        now.headerHeight == mHeaderH && now.footerHeight == mFooterH,
		    "header and footer");

		const float fontH = c.rowFont;
		const float mStatH = c.memoryFont * 1.2f;
		const float statBarH = 3.0f;
		const float statGap = std::max(2.0f, mPad * 0.18f);
		const int statRows = (c.hasRam ? 1 : 0) + (c.hasVram ? 1 : 0);
		const float statsH = statRows * (mStatH + statBarH + statGap);
		const float mStatsTop = mPanelH - mFooterH - mPad * 0.15f - statsH;
		float statY = mStatsTop;
		if (c.hasRam)
			statY += mStatH + statBarH + statGap;
		check(now.memoryY == mStatsTop && now.memoryHeight == mStatH && now.vramY == statY, "memory");

		const float mRowsY = mHeaderH + mPad * 0.20f;
		const float contentBottom = main ? mStatsTop - mPad * 0.60f : mPanelH - mFooterH - mPad * 0.20f;
		const float available = std::max(1.0f, contentBottom - mRowsY);
		check(now.rowsY == mRowsY, "rows");

		if (c.page == Shortcuts)
		{
			const int count = std::max(1, c.shortcuts);
			const float minRowH = std::max(26.0f, fontH * 1.20f);
			const int mVisibleShortcutRows = std::clamp(static_cast<int>(available / minRowH), 1, count);
			const float mShortcutRowH = std::min(available / mVisibleShortcutRows, 52.0f);
			const float mShortcutIconH = std::min(mShortcutRowH * 0.62f, 28.0f);
			const int mShortcutOffset = std::clamp(c.firstShortcut, 0, std::max(0, c.shortcuts - mVisibleShortcutRows));
			const float gap = std::max(5.0f, mShortcutIconH * 0.28f);
			const float labelH = std::min(mShortcutRowH * 0.7f, c.shortcutFont * 1.4f);
			check(now.seenShortcuts == mVisibleShortcutRows && now.shortcutHeight == mShortcutRowH && now.icon == mShortcutIconH &&
			        now.firstShortcut == mShortcutOffset && now.iconGap == gap && now.shortcutLabelHeight == labelH,
			    "shortcuts");
			return;
		}

		const float mRowH = std::min(fontH * 2.2f, std::max(1.0f, available / c.rows));
		const float textH = std::min(mRowH * 0.6f, fontH * 1.5f);
		check(now.rowHeight == mRowH && now.textHeight == textH, "height of the rows");
		if (c.page == SaveStates)
		{
			const float textX = mPad;
			const float textW = mPanelW - 2 * mPad;
			float mThumbH = std::min(mRowH * 0.70f, 58.0f);
			const float mThumbW = std::min(mThumbH * 16.0f / 9.0f, textW * 0.34f);
			mThumbH = mThumbW * 9.0f / 16.0f;
			const float thumbGap = std::max(8.0f, mPad * 0.3f);
			const float rowTextX = textX + mThumbW + thumbGap;
			const float rowTextW = std::max(1.0f, textW - mThumbW - thumbGap);
			const float saveTextH = std::min(mRowH * 0.78f, c.saveFont * 2.2f);
			check(now.thumb[0] == mThumbW && now.thumb[1] == mThumbH && now.saveX == rowTextX && now.saveWidth == rowTextW && now.saveHeight == saveTextH, "save states");
		}
	}

	void checkLayouts()
	{
		const auto font = []
		{ return static_cast<float>(below(600)) / 7.0f; };
		EsPanelContent content = {};
		content.screen[0] = static_cast<float>(320 + below(4000));
		content.screen[1] = static_cast<float>(200 + below(2200));
		for (float* height : { &content.titleFont, &content.gameFont, &content.hintFont, &content.rowFont, &content.memoryFont, &content.saveFont, &content.shortcutFont })
			*height = font();
		content.hintLines = 1 + below(3);
		content.rows = 1 + below(6);
		content.shortcuts = below(40);
		content.firstShortcut = below(40);
		content.page = static_cast<uint8_t>(below(3));
		content.hasGame = below(2) == 0;
		content.hasRam = below(2) == 0;
		content.hasVram = below(2) == 0;
		checkLayout(content);
	}

	void checkMemory()
	{
		// formatUsage
		const EsMemory memory = { static_cast<double>(below(100000)) / 777.0, static_cast<double>(below(100000)) / 777.0, below(101) };
		char buffer[64];
		snprintf(buffer, sizeof(buffer), "%.1f/%.1f GB  %d%%", memory.used, memory.total, memory.percent);
		std::string text;
		es_memory_text(&memory, &text, [](void* out, const uint8_t* data, size_t length)
		    { static_cast<std::string*>(out)->append(reinterpret_cast<const char*>(data), length); });
		check(text == buffer, "text of the memory");
	}

	void checkMachine()
	{
		// readSystemRam: only the total stays the same between two readings
		std::ifstream file("/proc/meminfo");
		std::string key;
		std::string unit;
		double value = 0.0;
		double totalKb = 0.0;
		while (file >> key >> value >> unit)
			if (key == "MemTotal:")
				totalKb = value;
		const EsMemory memory = es_memory_of_machine();
		check(memory.total == totalKb * 1024.0 / (1024.0 * 1024.0 * 1024.0), "memory of the machine");
		check(memory.used >= 0 && memory.used <= memory.total && memory.percent == std::lround(memory.used / memory.total * 100.0), "memory that is used");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 1000000; ++i)
		checkLayouts();
	for (int i = 0; i < 100000; ++i)
		checkMemory();
	checkMachine();

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
