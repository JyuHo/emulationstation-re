// Compares what is drawn in the panel shown over a game in Rust with the C++ code it replaced: GuiControlCenterRender.cpp.
// Built with -DES_TESTS=ON, run with ctest.

#include "es_rust.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace
{
	std::mt19937 generator(20261226);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float size(int limit)
	{
		return static_cast<float>(below(limit * 7)) / 7.0f;
	}

	std::vector<EsPanelShape> shapes;

	void drawRect(float x, float y, float w, float h, unsigned int color, unsigned int colorEnd, bool = false)
	{
		shapes.push_back({ { x, y }, { w, h }, 0.0f, color, colorEnd });
	}

	void drawRect(float x, float y, float w, float h, unsigned int color)
	{
		drawRect(x, y, w, h, color, color);
	}

	void drawRoundRect(float x, float y, float w, float h, float radius, unsigned int color)
	{
		shapes.push_back({ { x, y }, { w, h }, radius, color, color });
	}

	enum class Page
	{
		Main,
		SaveStates,
		Shortcuts
	};

	enum class Row
	{
		Volume,
		SaveStates,
		Shortcuts,
		Quit,
		Resume
	};

	constexpr int VisibleSaveRows = 6;

	struct Size
	{
		float height;
		float y() const
		{
			return height;
		}
	};

	// The fields that GuiControlCenter::render() read, with its code
	struct OldPanel
	{
		EsPanelLayout mLayout = {};
		Size mSize = {};
		unsigned int mSelectorColor = 0;
		unsigned int mSelectedColor = 0;
		unsigned int mWarningColor = 0;
		std::vector<Row> mMainRows;
		std::vector<uint32_t> mShortcutIcons;
		Page mPage = Page::Main;
		int mMainSelected = 0;
		int mSaveSelected = 0;
		int mSaveOffset = 0;
		int mVolume = 0;
		int mRamPercent = 0;
		int mVramPercent = 0;
		int saves = 0;
		bool mCanCreate = false;
		bool mConfirmDelete = false;
		bool mVolumeAvailable = false;
		bool mRamAvailable = false;
		bool mVramAvailable = false;
		size_t underCount = 0;

		int mainRowCount() const
		{
			return static_cast<int>(mMainRows.size());
		}
		int shortcutCount() const
		{
			return static_cast<int>(mShortcutIcons.size());
		}
		bool canCreateState() const
		{
			return mCanCreate;
		}
		int saveItemCount() const
		{
			return saves + (mCanCreate ? 1 : 0);
		}

		void render();
	};

	void OldPanel::render()
	{
		// The panel is flush with the left edge and full height, with a soft gradient from the
		// screen edge so the game shows through towards the list.
		drawRect(0, 0, mLayout.width, mSize.y(), 0x0A0B11F0, 0x0A0B11D2, true);
		drawRect(mLayout.width - 1, 0, 1, mSize.y(), 0xFFFFFF18);
		drawRect(0, 0, 3, mSize.y(), (mSelectorColor & 0xFFFFFF00u) | 0xA0u);

		const float headerLine = mLayout.headerHeight - mLayout.padding * 0.45f;
		drawRect(mLayout.padding, headerLine, mLayout.width - 2 * mLayout.padding, 1, 0xFFFFFF20);
		drawRect(mLayout.padding, headerLine, 46, 1, (mSelectorColor & 0xFFFFFF00u) | 0xE0u);

		const float footerLine = mSize.y() - mLayout.footerHeight + mLayout.padding * 0.45f;
		drawRect(mLayout.padding, footerLine, mLayout.width - 2 * mLayout.padding, 1, 0xFFFFFF12);

		float selectedY = -1;
		if (mPage == Page::Main && mainRowCount() > 0)
			selectedY = mLayout.rowsY + mMainSelected * mLayout.rowHeight;
		else if (mPage == Page::SaveStates && saveItemCount() > 0)
			selectedY = mLayout.rowsY + (mSaveSelected - mSaveOffset) * mLayout.rowHeight;

		if (selectedY >= 0)
		{
			const unsigned int selectionColor = mConfirmDelete ? mWarningColor : mSelectorColor;
			const float selectorX = mLayout.padding * 0.45f;
			const float selectorW = mLayout.width - mLayout.padding * 0.9f;
			drawRoundRect(selectorX, selectedY + mLayout.rowHeight * 0.08f, selectorW, mLayout.rowHeight * 0.84f, 10.0f,
			    (selectionColor & 0xFFFFFF00u) | 0x55u);
			drawRoundRect(selectorX, selectedY + mLayout.rowHeight * 0.22f, 3.0f, mLayout.rowHeight * 0.56f, 1.5f,
			    mConfirmDelete ? mWarningColor : mSelectedColor);
		}

		// Volume is the only row with a slider: a thin track keeps the value readable at a glance.
		if (mPage == Page::Main && mVolumeAvailable)
		{
			const int volumeRow = static_cast<int>(std::find(mMainRows.begin(), mMainRows.end(), Row::Volume) - mMainRows.begin());
			if (volumeRow < mainRowCount())
			{
				const float trackY = mLayout.rowsY + volumeRow * mLayout.rowHeight + mLayout.rowHeight * 0.76f;
				const float trackW = mLayout.width - 2 * mLayout.padding;
				drawRoundRect(mLayout.padding, trackY, trackW, 3.0f, 1.5f, 0xFFFFFF22);
				const float fillW = trackW * mVolume / 100.0f;
				if (fillW > 0)
					drawRoundRect(mLayout.padding, trackY, fillW, 3.0f, 1.5f, mSelectorColor);
			}
		}

		const float memoryW = mLayout.width - 2 * mLayout.padding;
		if (mPage == Page::Main && (mRamAvailable || mVramAvailable))
		{
			drawRect(mLayout.padding, mLayout.memoryY - mLayout.padding * 0.3f, memoryW, 1, 0xFFFFFF12);

			auto drawBar = [this, memoryW](float y, int percent)
			{
				drawRoundRect(mLayout.padding, y, memoryW, 4.0f, 2.0f, 0xFFFFFF18);
				const float fill = memoryW * std::clamp(percent, 0, 100) / 100.0f;
				if (fill > 0)
					drawRoundRect(mLayout.padding, y, fill, 4.0f, 2.0f, mSelectorColor);
			};

			if (mRamAvailable)
				drawBar(mLayout.memoryY + mLayout.memoryHeight + 2, mRamPercent);
			if (mVramAvailable)
				drawBar(mLayout.vramY + mLayout.memoryHeight + 2, mVramPercent);
		}

		if (mPage == Page::Shortcuts && mLayout.icon > 0)
		{
			const float gap = mLayout.iconGap;
			for (int i = 0; i < mLayout.seenShortcuts; ++i)
			{
				const int index = mLayout.firstShortcut + i;
				if (index >= shortcutCount())
					break;

				const float cy = mLayout.rowsY + i * mLayout.shortcutHeight + mLayout.shortcutHeight * 0.5f;
				for (size_t j = 0; j + 1 < static_cast<size_t>(mShortcutIcons[index]); ++j)
				{
					const float cx = mLayout.padding + j * (mLayout.icon + gap) + mLayout.icon + gap * 0.5f;
					drawRect(cx - gap * 0.35f, cy - 1, gap * 0.7f, 2, 0xFFFFFF66);
					drawRect(cx - 1, cy - gap * 0.35f, 2, gap * 0.7f, 0xFFFFFF66);
				}
			}
		}

		if (mPage == Page::SaveStates && mLayout.thumb[0] > 0)
		{
			const float thumbX = mLayout.padding;
			const int visible = std::min(VisibleSaveRows, saveItemCount());
			for (int i = 0; i < visible; ++i)
			{
				const int index = mSaveOffset + i;
				const float thumbY = mLayout.rowsY + i * mLayout.rowHeight + (mLayout.rowHeight - mLayout.thumb[1]) * 0.5f;
				drawRect(thumbX, thumbY, mLayout.thumb[0], mLayout.thumb[1], 0x00000066);

				if (canCreateState() && index == 0)
				{
					const float cx = thumbX + mLayout.thumb[0] * 0.5f;
					const float cy = thumbY + mLayout.thumb[1] * 0.5f;
					const float arm = std::min(mLayout.thumb[0], mLayout.thumb[1]) * 0.18f;
					drawRect(cx - arm, cy - 1, arm * 2, 2, mSelectorColor);
					drawRect(cx - 1, cy - arm, 2, arm * 2, mSelectorColor);
				}
			}
		}

		underCount = shapes.size();

		// Draw the thumbnail outline above the image so it stays visible even when the screenshot
		// fills the whole box.
		if (mPage == Page::SaveStates && mLayout.thumb[0] > 0)
		{
			const float thumbX = mLayout.padding;
			const int visible = std::min(VisibleSaveRows, saveItemCount());
			for (int i = 0; i < visible; ++i)
			{
				const float thumbY = mLayout.rowsY + i * mLayout.rowHeight + (mLayout.rowHeight - mLayout.thumb[1]) * 0.5f;
				drawRect(thumbX - 1, thumbY - 1, mLayout.thumb[0] + 2, 1, 0xFFFFFF20);
				drawRect(thumbX - 1, thumbY + mLayout.thumb[1], mLayout.thumb[0] + 2, 1, 0xFFFFFF20);
				drawRect(thumbX - 1, thumbY, 1, mLayout.thumb[1], 0xFFFFFF20);
				drawRect(thumbX + mLayout.thumb[0], thumbY, 1, mLayout.thumb[1], 0xFFFFFF20);
			}
		}
	}

	OldPanel randomPanel()
	{
		OldPanel panel;
		EsPanelLayout& layout = panel.mLayout;
		for (float* number : { &layout.width, &layout.padding, &layout.headerHeight, &layout.footerHeight, &layout.rowsY, &layout.rowHeight,
		         &layout.shortcutHeight, &layout.iconGap, &layout.memoryY, &layout.memoryHeight, &layout.vramY })
			*number = size(500);
		layout.icon = below(4) == 0 ? 0.0f : size(60);
		layout.thumb[0] = below(4) == 0 ? 0.0f : size(100);
		layout.thumb[1] = size(100);
		layout.seenShortcuts = below(8);
		layout.firstShortcut = below(4);
		panel.mSize.height = size(2200);
		panel.mSelectorColor = generator();
		panel.mSelectedColor = generator();
		panel.mWarningColor = generator();
		for (const Row row : { Row::Volume, Row::SaveStates, Row::Shortcuts, Row::Quit, Row::Resume })
			if (below(4) != 0)
				panel.mMainRows.push_back(row);
		for (int i = below(9); i > 0; --i)
			panel.mShortcutIcons.push_back(static_cast<uint32_t>(below(5)));
		panel.mPage = static_cast<Page>(below(3));
		panel.mMainSelected = below(5);
		panel.mSaveOffset = below(3);
		panel.mSaveSelected = panel.mSaveOffset + below(6);
		panel.mVolume = below(101);
		panel.mRamPercent = below(120) - 5;
		panel.mVramPercent = below(120) - 5;
		panel.saves = below(9);
		panel.mCanCreate = below(2) == 0;
		panel.mConfirmDelete = below(4) == 0;
		panel.mVolumeAvailable = below(2) == 0;
		panel.mRamAvailable = below(2) == 0;
		panel.mVramAvailable = below(2) == 0;
		return panel;
	}

	// As in GuiControlCenterRender.cpp now
	size_t renderNew(const OldPanel& panel)
	{
		EsPanelState state = {};
		state.height = panel.mSize.y();
		state.selector = panel.mSelectorColor;
		state.selected = panel.mSelectedColor;
		state.warning = panel.mWarningColor;
		state.volume = panel.mVolume;
		state.ram = panel.mRamAvailable ? std::max(panel.mRamPercent, 0) : -1;
		state.vram = panel.mVramAvailable ? std::max(panel.mVramPercent, 0) : -1;
		state.saves = std::min(VisibleSaveRows, panel.saveItemCount());
		state.hasNewSave = panel.canCreateState() && panel.mSaveOffset == 0;
		state.isDeleting = panel.mConfirmDelete;
		state.page = static_cast<uint8_t>(panel.mPage);
		state.selectedRow = -1;
		if (panel.mPage == Page::Main && panel.mainRowCount() > 0)
			state.selectedRow = panel.mMainSelected;
		else if (panel.mPage == Page::SaveStates && panel.saveItemCount() > 0)
			state.selectedRow = panel.mSaveSelected - panel.mSaveOffset;

		const auto volumeRow = std::find(panel.mMainRows.cbegin(), panel.mMainRows.cend(), Row::Volume);
		state.volumeRow = panel.mVolumeAvailable && volumeRow != panel.mMainRows.cend() ? static_cast<int>(volumeRow - panel.mMainRows.cbegin()) : -1;

		std::vector<uint32_t> buttons;
		for (int i = panel.mLayout.firstShortcut; i < std::min(panel.mLayout.firstShortcut + panel.mLayout.seenShortcuts, panel.shortcutCount()); ++i)
			buttons.push_back(panel.mShortcutIcons[i]);

		const auto draw = [](const EsPanelShape* shape)
		{ shapes.push_back(*shape); };
		es_side_panel_under(&panel.mLayout, &state, { buttons.data(), buttons.size() }, draw);
		const size_t underCount = shapes.size();
		es_side_panel_over(&panel.mLayout, &state, draw);
		return underCount;
	}

	bool isSame(const EsPanelShape& first, const EsPanelShape& second)
	{
		return std::equal(first.place, first.place + 2, second.place) && std::equal(first.size, first.size + 2, second.size) &&
		    first.radius == second.radius && first.top == second.top && first.bottom == second.bottom;
	}
}   // namespace

int main()
{
	int failures = 0;
	size_t drawn = 0;
	for (int i = 0; i < 500000; ++i)
	{
		OldPanel panel = randomPanel();
		shapes.clear();
		panel.render();
		const std::vector<EsPanelShape> before = shapes;

		shapes.clear();
		const size_t underCount = renderNew(panel);
		drawn += shapes.size();
		if (underCount == panel.underCount && std::equal(shapes.begin(), shapes.end(), before.begin(), before.end(), isSame))
			continue;

		if (++failures <= 10)
			printf("FAILED panel %d, page %d: %zu shapes, %zu before\n", i, static_cast<int>(panel.mPage), shapes.size(), before.size());
	}

	if (failures == 0)
		printf("OK: the same as the C++ code, %zu shapes\n", drawn);
	return failures == 0 ? 0 : 1;
}
