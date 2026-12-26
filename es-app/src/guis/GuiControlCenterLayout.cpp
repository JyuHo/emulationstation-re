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
	const bool main = mPage == Page::Main;
	const bool savePage = mPage == Page::SaveStates;
	const bool gameVisible = !mGame->getText().empty();
	const auto fontHeight = [](const std::shared_ptr<TextComponent>& text)
	{ return text->getFont()->getHeight(); };

	EsPanelContent content = {};
	content.screen[0] = Renderer::getScreenWidth();
	content.screen[1] = Renderer::getScreenHeight();
	content.titleFont = fontHeight(mTitle);
	content.gameFont = fontHeight(mGame);
	content.hintFont = fontHeight(mHint);
	content.rowFont = fontHeight(mQuit);
	content.memoryFont = fontHeight(mRamLabel);
	content.saveFont = fontHeight(mSaveRows[0]);
	content.shortcutFont = fontHeight(mShortcutLabels.empty() ? mQuit : mShortcutLabels[0]);
	content.hintLines = hintLineCount();
	content.rows = savePage ? std::max(3, visibleSaveRows()) : mainRowCount();
	content.shortcuts = shortcutCount();
	content.firstShortcut = mLayout.firstShortcut;
	content.page = static_cast<uint8_t>(mPage);
	content.hasGame = gameVisible;
	content.hasRam = mRamAvailable;
	content.hasVram = mVramAvailable;
	mLayout = es_side_panel_layout(&content);

	const float textX = mLayout.padding;
	const float textW = mLayout.width - 2 * mLayout.padding;
	const float textH = mLayout.textHeight;

	mTitle->setPosition(textX, mLayout.padding);
	mTitle->setSize(textW, mLayout.titleHeight);

	mGame->setPosition(textX, mLayout.padding + mLayout.titleHeight);
	mGame->setSize(textW, mLayout.gameHeight);
	mGame->setVisible(gameVisible);

	mHint->setPosition(textX, content.screen[1] - mLayout.padding - mLayout.hintHeight);
	mHint->setSize(textW, mLayout.hintHeight);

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

	if (main)   // layout row
	{
		for (int i = 0; i < mainRowCount(); ++i)   // layout row
		{
			const float rowY = mLayout.rowsY + i * mLayout.rowHeight;
			const float textY = rowY + (mLayout.rowHeight - textH) * 0.5f;
			switch (mainRowAt(i))
			{
			case Row::Volume:
				mVolumeLabel->setPosition(textX, rowY + mLayout.rowHeight * 0.14f);
				mVolumeLabel->setSize(textW * 0.6f, textH);
				mVolumeValue->setPosition(textX + textW * 0.6f, rowY + mLayout.rowHeight * 0.14f);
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
		const int visible = std::min(VisibleSaveRows, saveItemCount());
		for (int i = 0; i < VisibleSaveRows; ++i)   // layout row
		{
			if (i >= visible)   // layout row
				break;

			const float rowY = mLayout.rowsY + i * mLayout.rowHeight;
			mSaveRows[i]->setPosition(mLayout.saveX, rowY + (mLayout.rowHeight - mLayout.saveHeight) * 0.5f);
			mSaveRows[i]->setSize(mLayout.saveWidth, mLayout.saveHeight);
			mSaveRows[i]->setVisible(true);

			mSaveThumbs[i]->setPosition(textX, rowY + (mLayout.rowHeight - mLayout.thumb[1]) * 0.5f);
			mSaveThumbs[i]->setMaxSize(mLayout.thumb[0], mLayout.thumb[1]);
		}

		mEmptyStates->setPosition(textX, mLayout.rowsY + (mLayout.rowHeight - textH) * 0.5f);
		mEmptyStates->setSize(textW, textH);

		refreshSaveRows();
	}
	else
	{
		const float gap = mLayout.iconGap;
		const float labelH = mLayout.shortcutLabelHeight;

		for (int i = 0; i < mLayout.seenShortcuts; ++i)   // layout row
		{
			const int index = mLayout.firstShortcut + i;
			if (index >= shortcutCount())   // layout row
				break;

			const float rowY = mLayout.rowsY + i * mLayout.shortcutHeight;
			const float iconY = rowY + (mLayout.shortcutHeight - mLayout.icon) * 0.5f;
			const float comboW = mShortcutIcons[index].size() * mLayout.icon +
			    (mShortcutIcons[index].size() - 1) * gap;
			const float labelX = textX + comboW + gap * 1.5f;
			const float labelW = std::max(1.0f, textW - comboW - gap * 1.5f);

			for (size_t j = 0; j < mShortcutIcons[index].size(); ++j)   // layout row
			{
				auto& icon = mShortcutIcons[index][j];
				icon->setPosition(textX + j * (mLayout.icon + gap), iconY);
				icon->setMaxSize(mLayout.icon, mLayout.icon);
				icon->setVisible(true);
			}

			auto& label = mShortcutLabels[index];
			label->setPosition(labelX, rowY + (mLayout.shortcutHeight - labelH) * 0.5f);
			label->setSize(labelW, labelH);
			label->setVisible(true);
		}
	}

	// RAM and VRAM of the machine, above the footer on the main page.
	const auto placeMemory = [&](const std::shared_ptr<TextComponent>& label, const std::shared_ptr<TextComponent>& value, float y)
	{
		label->setPosition(textX, y);
		label->setSize(textW * 0.25f, mLayout.memoryHeight);
		value->setPosition(textX + textW * 0.25f, y);
		value->setSize(textW * 0.75f, mLayout.memoryHeight);
	};
	if (mRamAvailable)   // layout row
		placeMemory(mRamLabel, mRamValue, mLayout.memoryY);
	if (mVramAvailable)   // layout row
		placeMemory(mVramLabel, mVramValue, mLayout.vramY);

	mRamLabel->setVisible(main && mRamAvailable);
	mRamValue->setVisible(main && mRamAvailable);
	mVramLabel->setVisible(main && mVramAvailable);
	mVramValue->setVisible(main && mVramAvailable);
}
