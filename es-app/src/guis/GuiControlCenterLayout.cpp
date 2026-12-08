#include "guis/GuiControlCenter.h"

#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "ThemeData.h"
#include "Window.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "renderers/Renderer.h"   // layout row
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

void GuiControlCenter::relayout()
{
	const float width = Renderer::getScreenWidth();     // layout row
	const float height = Renderer::getScreenHeight();   // layout row

	mPad = std::clamp(height * 0.03f, 12.0f, 32.0f);
	mPanelX = 0;
	mPanelY = 0;
	mPanelW = std::clamp(width * 0.30f, 300.0f, 440.0f);
	mPanelH = height;

	const bool main = mPage == Page::Main;
	const bool savePage = mPage == Page::SaveStates;
	const bool shortcutPage = mPage == Page::Shortcuts;
	const bool gameVisible = !mGame->getText().empty();

	const float titleH = mTitle->getFont()->getHeight() * 1.35f;
	const float gameH = mGame->getFont()->getHeight() * 1.30f;
	const float hintH = mHint->getFont()->getHeight() * (hintLineCount() * 1.15f + 0.2f);
	mHeaderH = mPad + titleH + (gameVisible ? gameH : 0.0f) + mPad * 0.55f;
	mFooterH = mPad * 0.55f + hintH + mPad * 0.75f;

	const float fontH = mQuit->getFont()->getHeight();
	const int rows = savePage ? std::max(3, visibleSaveRows()) : mainRowCount();

	// Stats are anchored above the footer. Reserve their height before placing
	// the rows, otherwise the last row overlaps them on short screens.
	const float statFontH = mRamLabel->getFont()->getHeight();
	mStatH = statFontH * 1.2f;
	const float statBarH = 3.0f;
	const float statGap = std::max(2.0f, mPad * 0.18f);
	const int statRows = (mRamAvailable ? 1 : 0) + (mVramAvailable ? 1 : 0);
	const float statsH = statRows * (mStatH + statBarH + statGap);
	mStatsTop = mPanelH - mFooterH - mPad * 0.15f - statsH;

	mRowsY = mHeaderH + mPad * 0.20f;
	const float contentBottom = main ? mStatsTop - mPad * 0.60f : mPanelH - mFooterH - mPad * 0.20f;
	const float available = std::max(1.0f, contentBottom - mRowsY);

	if (shortcutPage)   // layout row
	{
		const int count = std::max(1, shortcutCount());
		const float minRowH = std::max(26.0f, fontH * 1.20f);
		mVisibleShortcutRows = std::clamp(static_cast<int>(available / minRowH), 1, count);
		mShortcutRowH = std::min(available / mVisibleShortcutRows, 52.0f);
		mShortcutIconH = std::min(mShortcutRowH * 0.62f, 28.0f);
		mShortcutOffset = std::clamp(mShortcutOffset, 0, std::max(0, shortcutCount() - mVisibleShortcutRows));
	}
	else
	{
		// Keep the rows compact: 2.2x the font instead of 2.9x. On a 480p
		// panel the old maximum alone used more than the available height.
		mRowH = std::min(fontH * 2.2f, std::max(1.0f, available / rows));
	}

	mTitle->setPosition(mPanelX + mPad, mPanelY + mPad);
	mTitle->setSize(mPanelW - 2 * mPad, titleH);

	mGame->setPosition(mPanelX + mPad, mPanelY + mPad + titleH);
	mGame->setSize(mPanelW - 2 * mPad, gameH);
	mGame->setVisible(gameVisible);

	mHint->setPosition(mPanelX + mPad, mPanelH - mPad - hintH);
	mHint->setSize(mPanelW - 2 * mPad, hintH);

	mVolumeLabel->setVisible(main && mVolumeAvailable);
	mVolumeValue->setVisible(main && mVolumeAvailable);
	mSaveStatesLabel->setVisible(main && mSaveStatesAvailable);
	mSaveStatesCount->setVisible(main && mSaveStatesAvailable);
	mShortcutsLabel->setVisible(main);
	mQuit->setVisible(main);
	mResume->setVisible(main);
	mEmptyStates->setVisible(savePage && saveItemCount() == 0);

	for (auto& row : mSaveRows)   // layout row
		row->setVisible(false);
	for (auto& thumb : mSaveThumbs)   // layout row
		thumb->setVisible(false);
	for (auto& label : mShortcutLabels)   // layout row
		label->setVisible(false);
	for (auto& icons : mShortcutIcons)   // layout row
		for (auto& icon : icons)         // layout row
			icon->setVisible(false);

	const float textX = mPanelX + mPad;
	const float textW = mPanelW - 2 * mPad;
	const float textH = std::min(mRowH * 0.6f, fontH * 1.5f);

	if (main)   // layout row
	{
		for (int i = 0; i < mainRowCount(); ++i)   // layout row
		{
			const float rowY = mRowsY + i * mRowH;
			const float textY = rowY + (mRowH - textH) * 0.5f;
			switch (mainRowAt(i))
			{
			case Row::Volume:
				mVolumeLabel->setPosition(textX, rowY + mRowH * 0.14f);
				mVolumeLabel->setSize(textW * 0.6f, textH);
				mVolumeValue->setPosition(textX + textW * 0.6f, rowY + mRowH * 0.14f);
				mVolumeValue->setSize(textW * 0.4f, textH);
				break;
			case Row::SaveStates:
				mSaveStatesLabel->setPosition(textX, textY);
				mSaveStatesLabel->setSize(textW * 0.75f, textH);
				mSaveStatesCount->setPosition(textX + textW * 0.75f, textY);
				mSaveStatesCount->setSize(textW * 0.25f, textH);
				break;
			case Row::Shortcuts:
				mShortcutsLabel->setPosition(textX, textY);
				mShortcutsLabel->setSize(textW, textH);
				break;
			case Row::Quit:
				mQuit->setPosition(textX, textY);
				mQuit->setSize(textW, textH);
				break;
			case Row::Resume:
				mResume->setPosition(textX, textY);
				mResume->setSize(textW, textH);
				break;
			}
		}
	}
	else if (savePage)   // layout row
	{
		// Each row gets a small game screenshot on the left, with the label and date stacked
		// beside it. A wider thumbnail would leave too little room for the date.
		mThumbH = std::min(mRowH * 0.70f, 58.0f);
		mThumbW = std::min(mThumbH * 16.0f / 9.0f, textW * 0.34f);
		mThumbH = mThumbW * 9.0f / 16.0f;
		const float thumbGap = std::max(8.0f, mPad * 0.3f);
		const float rowTextX = textX + mThumbW + thumbGap;
		const float rowTextW = std::max(1.0f, textW - mThumbW - thumbGap);
		const float saveTextH = std::min(mRowH * 0.78f, mSaveRows[0]->getFont()->getHeight() * 2.2f);

		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < VisibleSaveRows; ++i)   // layout row
		{
			if (i >= visible)   // layout row
				break;

			const float rowY = mRowsY + i * mRowH;
			mSaveRows[i]->setPosition(rowTextX, rowY + (mRowH - saveTextH) * 0.5f);
			mSaveRows[i]->setSize(rowTextW, saveTextH);
			mSaveRows[i]->setVisible(true);

			mSaveThumbs[i]->setPosition(textX, rowY + (mRowH - mThumbH) * 0.5f);
			mSaveThumbs[i]->setMaxSize(mThumbW, mThumbH);
		}

		mEmptyStates->setPosition(textX, mRowsY + (mRowH - textH) * 0.5f);
		mEmptyStates->setSize(textW, textH);

		refreshSaveRows();
	}
	else
	{
		const float gap = std::max(5.0f, mShortcutIconH * 0.28f);
		const float labelFontH = mShortcutLabels.empty() ? fontH : mShortcutLabels[0]->getFont()->getHeight();
		const float labelH = std::min(mShortcutRowH * 0.7f, labelFontH * 1.4f);

		for (int i = 0; i < mVisibleShortcutRows; ++i)   // layout row
		{
			const int index = mShortcutOffset + i;
			if (index >= shortcutCount())   // layout row
				break;

			const float rowY = mRowsY + i * mShortcutRowH;
			const float iconY = rowY + (mShortcutRowH - mShortcutIconH) * 0.5f;
			const float comboW = mShortcutIcons[index].size() * mShortcutIconH +
			    (mShortcutIcons[index].size() - 1) * gap;
			const float labelX = textX + comboW + gap * 1.5f;
			const float labelW = std::max(1.0f, textW - comboW - gap * 1.5f);

			for (size_t j = 0; j < mShortcutIcons[index].size(); ++j)   // layout row
			{
				auto& icon = mShortcutIcons[index][j];
				icon->setPosition(textX + j * (mShortcutIconH + gap), iconY);
				icon->setMaxSize(mShortcutIconH, mShortcutIconH);
				icon->setVisible(true);
			}

			auto& label = mShortcutLabels[index];
			label->setPosition(labelX, rowY + (mShortcutRowH - labelH) * 0.5f);
			label->setSize(labelW, labelH);
			label->setVisible(true);
		}
	}

	// RAM and VRAM of the machine, above the footer on the main page.
	mStatBarW = textW;
	float statY = mStatsTop;
	if (mRamAvailable)   // layout row
	{
		mRamLabel->setPosition(textX, statY);
		mRamLabel->setSize(textW * 0.25f, mStatH);
		mRamValue->setPosition(textX + textW * 0.25f, statY);
		mRamValue->setSize(textW * 0.75f, mStatH);
		mRamBarY = statY + mStatH + 2;
		statY += mStatH + statBarH + statGap;
	}
	if (mVramAvailable)   // layout row
	{
		mVramLabel->setPosition(textX, statY);
		mVramLabel->setSize(textW * 0.25f, mStatH);
		mVramValue->setPosition(textX + textW * 0.25f, statY);
		mVramValue->setSize(textW * 0.75f, mStatH);
		mVramBarY = statY + mStatH + 2;
	}

	mRamLabel->setVisible(main && mRamAvailable);
	mRamValue->setVisible(main && mRamAvailable);
	mVramLabel->setVisible(main && mVramAvailable);
	mVramValue->setVisible(main && mVramAvailable);
}
