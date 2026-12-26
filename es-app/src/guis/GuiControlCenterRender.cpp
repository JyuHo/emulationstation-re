#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "guis/GuiControlCenterSystemInfo.h"
#include "utils/FileSystemUtil.h"

using namespace ControlCenterSystem;

#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

void GuiControlCenter::render(const Transform4x4f& parentTrans)
{
	const Transform4x4f trans = parentTrans * getTransform();
	Renderer::setMatrix(trans);

	// A light scrim keeps the panel readable without hiding the game.
	Renderer::drawRect(0, 0, Renderer::getScreenWidth(), Renderer::getScreenHeight(), 0x00000030);

	// The panel is flush with the left edge and full height, with a soft gradient from the
	// screen edge so the game shows through towards the list.
	Renderer::drawRect(0, 0, mLayout.width, mSize.y(), 0x0A0B11F0, 0x0A0B11D2, true);
	Renderer::drawRect(mLayout.width - 1, 0, 1, mSize.y(), 0xFFFFFF18);
	Renderer::drawRect(0, 0, 3, mSize.y(), (mSelectorColor & 0xFFFFFF00u) | 0xA0u);

	const float headerLine = mLayout.headerHeight - mLayout.padding * 0.45f;
	Renderer::drawRect(mLayout.padding, headerLine, mLayout.width - 2 * mLayout.padding, 1, 0xFFFFFF20);
	Renderer::drawRect(mLayout.padding, headerLine, 46, 1, (mSelectorColor & 0xFFFFFF00u) | 0xE0u);

	const float footerLine = mSize.y() - mLayout.footerHeight + mLayout.padding * 0.45f;
	Renderer::drawRect(mLayout.padding, footerLine, mLayout.width - 2 * mLayout.padding, 1, 0xFFFFFF12);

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
		Renderer::drawRoundRect(selectorX, selectedY + mLayout.rowHeight * 0.08f, selectorW, mLayout.rowHeight * 0.84f, 10.0f,
		    (selectionColor & 0xFFFFFF00u) | 0x55u);
		Renderer::drawRoundRect(selectorX, selectedY + mLayout.rowHeight * 0.22f, 3.0f, mLayout.rowHeight * 0.56f, 1.5f,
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
			Renderer::drawRoundRect(mLayout.padding, trackY, trackW, 3.0f, 1.5f, 0xFFFFFF22);
			const float fillW = trackW * mVolume / 100.0f;
			if (fillW > 0)
				Renderer::drawRoundRect(mLayout.padding, trackY, fillW, 3.0f, 1.5f, mSelectorColor);
		}
	}

	const float memoryW = mLayout.width - 2 * mLayout.padding;
	if (mPage == Page::Main && (mRamAvailable || mVramAvailable))
	{
		Renderer::drawRect(mLayout.padding, mLayout.memoryY - mLayout.padding * 0.3f, memoryW, 1, 0xFFFFFF12);

		auto drawBar = [this, memoryW](float y, int percent)
		{
			Renderer::drawRoundRect(mLayout.padding, y, memoryW, 4.0f, 2.0f, 0xFFFFFF18);
			const float fill = memoryW * std::clamp(percent, 0, 100) / 100.0f;
			if (fill > 0)
				Renderer::drawRoundRect(mLayout.padding, y, fill, 4.0f, 2.0f, mSelectorColor);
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
			for (size_t j = 0; j + 1 < mShortcutIcons[index].size(); ++j)
			{
				const float cx = mLayout.padding + j * (mLayout.icon + gap) + mLayout.icon + gap * 0.5f;
				Renderer::drawRect(cx - gap * 0.35f, cy - 1, gap * 0.7f, 2, 0xFFFFFF66);
				Renderer::drawRect(cx - 1, cy - gap * 0.35f, 2, gap * 0.7f, 0xFFFFFF66);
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
			Renderer::drawRect(thumbX, thumbY, mLayout.thumb[0], mLayout.thumb[1], 0x00000066);

			if (canCreateState() && index == 0)
			{
				const float cx = thumbX + mLayout.thumb[0] * 0.5f;
				const float cy = thumbY + mLayout.thumb[1] * 0.5f;
				const float arm = std::min(mLayout.thumb[0], mLayout.thumb[1]) * 0.18f;
				Renderer::drawRect(cx - arm, cy - 1, arm * 2, 2, mSelectorColor);
				Renderer::drawRect(cx - 1, cy - arm, 2, arm * 2, mSelectorColor);
			}
		}
	}

	GuiComponent::render(parentTrans);

	// Draw the thumbnail outline above the image so it stays visible even when the screenshot
	// fills the whole box.
	if (mPage == Page::SaveStates && mLayout.thumb[0] > 0)
	{
		Renderer::setMatrix(trans);
		const float thumbX = mLayout.padding;
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < visible; ++i)
		{
			const float thumbY = mLayout.rowsY + i * mLayout.rowHeight + (mLayout.rowHeight - mLayout.thumb[1]) * 0.5f;
			Renderer::drawRect(thumbX - 1, thumbY - 1, mLayout.thumb[0] + 2, 1, 0xFFFFFF20);
			Renderer::drawRect(thumbX - 1, thumbY + mLayout.thumb[1], mLayout.thumb[0] + 2, 1, 0xFFFFFF20);
			Renderer::drawRect(thumbX - 1, thumbY, 1, mLayout.thumb[1], 0xFFFFFF20);
			Renderer::drawRect(thumbX + mLayout.thumb[0], thumbY, 1, mLayout.thumb[1], 0xFFFFFF20);
		}
	}
}
