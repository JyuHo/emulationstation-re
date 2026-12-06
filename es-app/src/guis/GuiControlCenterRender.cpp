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
	Renderer::drawRect(mPanelX, mPanelY, mPanelW, mPanelH, 0x0A0B11F0, 0x0A0B11D2, true);
	Renderer::drawRect(mPanelX + mPanelW - 1, mPanelY, 1, mPanelH, 0xFFFFFF18);
	Renderer::drawRect(mPanelX, mPanelY, 3, mPanelH, (mSelectorColor & 0xFFFFFF00u) | 0xA0u);

	const float headerLine = mHeaderH - mPad * 0.45f;
	Renderer::drawRect(mPad, headerLine, mPanelW - 2 * mPad, 1, 0xFFFFFF20);
	Renderer::drawRect(mPad, headerLine, 46, 1, (mSelectorColor & 0xFFFFFF00u) | 0xE0u);

	const float footerLine = mPanelH - mFooterH + mPad * 0.45f;
	Renderer::drawRect(mPad, footerLine, mPanelW - 2 * mPad, 1, 0xFFFFFF12);

	float selectedY = -1;
	if (mPage == Page::Main && mainRowCount() > 0)
		selectedY = mRowsY + mMainSelected * mRowH;
	else if (mPage == Page::SaveStates && saveItemCount() > 0)
		selectedY = mRowsY + (mSaveSelected - mSaveOffset) * mRowH;

	if (selectedY >= 0)
	{
		const unsigned int selectionColor = mConfirmDelete ? mWarningColor : mSelectorColor;
		const float selectorX = mPanelX + mPad * 0.45f;
		const float selectorW = mPanelW - mPad * 0.9f;
		Renderer::drawRoundRect(selectorX, selectedY + mRowH * 0.08f, selectorW, mRowH * 0.84f, 10.0f,
		    (selectionColor & 0xFFFFFF00u) | 0x55u);
		Renderer::drawRoundRect(selectorX, selectedY + mRowH * 0.22f, 3.0f, mRowH * 0.56f, 1.5f,
		    mConfirmDelete ? mWarningColor : mSelectedColor);
	}

	// Volume is the only row with a slider: a thin track keeps the value readable at a glance.
	if (mPage == Page::Main && mVolumeAvailable)
	{
		const int volumeRow = static_cast<int>(std::find(mMainRows.begin(), mMainRows.end(), Row::Volume) - mMainRows.begin());
		if (volumeRow < mainRowCount())
		{
			const float trackY = mRowsY + volumeRow * mRowH + mRowH * 0.76f;
			const float trackW = mPanelW - 2 * mPad;
			Renderer::drawRoundRect(mPanelX + mPad, trackY, trackW, 3.0f, 1.5f, 0xFFFFFF22);
			const float fillW = trackW * mVolume / 100.0f;
			if (fillW > 0)
				Renderer::drawRoundRect(mPanelX + mPad, trackY, fillW, 3.0f, 1.5f, mSelectorColor);
		}
	}

	if (mPage == Page::Main && mStatBarW > 0 && (mRamAvailable || mVramAvailable))
	{
		Renderer::drawRect(mPanelX + mPad, mStatsTop - mPad * 0.3f, mStatBarW, 1, 0xFFFFFF12);

		auto drawBar = [this](float y, int percent)
		{
			Renderer::drawRoundRect(mPanelX + mPad, y, mStatBarW, 4.0f, 2.0f, 0xFFFFFF18);
			const float fill = mStatBarW * std::clamp(percent, 0, 100) / 100.0f;
			if (fill > 0)
				Renderer::drawRoundRect(mPanelX + mPad, y, fill, 4.0f, 2.0f, mSelectorColor);
		};

		if (mRamAvailable)
			drawBar(mRamBarY, mRamPercent);
		if (mVramAvailable)
			drawBar(mVramBarY, mVramPercent);
	}

	if (mPage == Page::Shortcuts && mShortcutIconH > 0)
	{
		const float gap = std::max(5.0f, mShortcutIconH * 0.28f);
		for (int i = 0; i < mVisibleShortcutRows; ++i)
		{
			const int index = mShortcutOffset + i;
			if (index >= shortcutCount())
				break;

			const float cy = mRowsY + i * mShortcutRowH + mShortcutRowH * 0.5f;
			for (size_t j = 0; j + 1 < mShortcutIcons[index].size(); ++j)
			{
				const float cx = mPanelX + mPad + j * (mShortcutIconH + gap) + mShortcutIconH + gap * 0.5f;
				Renderer::drawRect(cx - gap * 0.35f, cy - 1, gap * 0.7f, 2, 0xFFFFFF66);
				Renderer::drawRect(cx - 1, cy - gap * 0.35f, 2, gap * 0.7f, 0xFFFFFF66);
			}
		}
	}

	if (mPage == Page::SaveStates && mThumbW > 0)
	{
		const float thumbX = mPanelX + mPad;
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < visible; ++i)
		{
			const int index = mSaveOffset + i;
			const float thumbY = mRowsY + i * mRowH + (mRowH - mThumbH) * 0.5f;
			Renderer::drawRect(thumbX, thumbY, mThumbW, mThumbH, 0x00000066);

			if (canCreateState() && index == 0)
			{
				const float cx = thumbX + mThumbW * 0.5f;
				const float cy = thumbY + mThumbH * 0.5f;
				const float arm = std::min(mThumbW, mThumbH) * 0.18f;
				Renderer::drawRect(cx - arm, cy - 1, arm * 2, 2, mSelectorColor);
				Renderer::drawRect(cx - 1, cy - arm, 2, arm * 2, mSelectorColor);
			}
		}
	}

	GuiComponent::render(parentTrans);

	// Draw the thumbnail outline above the image so it stays visible even when the screenshot
	// fills the whole box.
	if (mPage == Page::SaveStates && mThumbW > 0)
	{
		Renderer::setMatrix(trans);
		const float thumbX = mPanelX + mPad;
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < visible; ++i)
		{
			const float thumbY = mRowsY + i * mRowH + (mRowH - mThumbH) * 0.5f;
			Renderer::drawRect(thumbX - 1, thumbY - 1, mThumbW + 2, 1, 0xFFFFFF20);
			Renderer::drawRect(thumbX - 1, thumbY + mThumbH, mThumbW + 2, 1, 0xFFFFFF20);
			Renderer::drawRect(thumbX - 1, thumbY, 1, mThumbH, 0xFFFFFF20);
			Renderer::drawRect(thumbX + mThumbW, thumbY, 1, mThumbH, 0xFFFFFF20);
		}
	}
}
