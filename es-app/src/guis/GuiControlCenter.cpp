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

GuiControlCenter::GuiControlCenter(Window* window, const std::string& game, int volume, bool volumeAvailable,
    const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable, bool saveStatesCreatable,
    bool saveStatesViaHotkey, const std::function<void(int)>& onVolume, const std::function<void()>& onQuit,
    const std::function<void(int)>& onLoadState, const std::function<void(int)>& onDeleteState,
    const std::function<void()>& onCreateState, const std::function<void(bool)>& onAwaitSave)
    : GuiComponent(window), mSaveStates(saveStates), mMainRows(),
      mOnVolume(onVolume), mOnQuit(onQuit), mOnLoadState(onLoadState),
      mOnDeleteState(onDeleteState), mOnCreateState(onCreateState), mOnAwaitSave(onAwaitSave),
      mVolume(std::clamp(volume, 0, 100)), mVolumeAvailable(volumeAvailable),
      mSaveStatesAvailable(saveStatesAvailable), mSaveStatesCreatable(saveStatesCreatable),
      mSaveStatesViaHotkey(saveStatesViaHotkey)
{
	if (mVolume > 0)
		mRestoreVolume = mVolume;

	if (mVolumeAvailable)
		mMainRows.push_back(Row::Volume);
	if (mSaveStatesAvailable)
		mMainRows.push_back(Row::SaveStates);
	mMainRows.push_back(Row::Shortcuts);
	mMainRows.push_back(Row::Quit);
	mMainRows.push_back(Row::Resume);

	const auto& theme = ThemeData::getMenuTheme();
	mTextColor = theme->Text.color;
	mDimColor = theme->TextSmall.color;
	mTitleColor = theme->Title.color;
	mHintColor = (mTextColor & 0xFFFFFF00u) | 0xB0u;
	mSelectedColor = theme->Text.selectedColor;
	mSelectorColor = theme->Text.selectorColor;

	// The same chords the emulator generators write, with the same button images as the
	// controller configuration screen.
	mShortcuts = {
		{ _("CONTROL CENTER"), { ":/help/button_hotkey.svg", ":/help/button_select.svg" } },
		{ _("QUIT GAME"), { ":/help/button_hotkey.svg", ":/help/button_start.svg" } },
		{ _("MENU / PAUSE"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("b") } },
		{ _("RESET GAME"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("a") } },
		{ _("LOAD STATE"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("x") } },
		{ _("SAVE STATE"), { ":/help/button_hotkey.svg", InputConfig::buttonImage("y") } },
		{ _("STATE SLOT"), { ":/help/button_hotkey.svg", ":/help/dpad_updown.svg" } },
		{ _("REWIND"), { ":/help/button_hotkey.svg", ":/help/dpad_left.svg" } },
		{ _("FAST FORWARD"), { ":/help/button_hotkey.svg", ":/help/dpad_right.svg" } },
		{ _("SCREENSHOT"), { ":/help/button_hotkey.svg", ":/help/button_l.svg" } },
		{ _("SHADERS"), { ":/help/button_hotkey.svg", ":/help/button_lt.svg", ":/help/button_rt.svg" } },
	};

	mTitle = std::make_shared<TextComponent>(mWindow, _("CONTROL CENTER"), theme->Title.font, theme->Title.color, ALIGN_LEFT);
	mTitle->setUppercase(true);

	mGame = std::make_shared<TextComponent>(mWindow, game, theme->TextSmall.font, mDimColor, ALIGN_LEFT);

	mVolumeLabel = std::make_shared<TextComponent>(mWindow, _("VOLUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mVolumeValue = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, mTextColor, ALIGN_RIGHT);
	mSaveStatesLabel = std::make_shared<TextComponent>(mWindow, _("SAVE STATES"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mSaveStatesCount = std::make_shared<TextComponent>(mWindow, "", theme->Text.font, mDimColor, ALIGN_RIGHT);
	mShortcutsLabel = std::make_shared<TextComponent>(mWindow, _("SHORTCUTS"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mRamLabel = std::make_shared<TextComponent>(mWindow, _("RAM"), theme->TextSmall.font, mDimColor, ALIGN_LEFT);
	mRamValue = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mTextColor, ALIGN_RIGHT);
	mVramLabel = std::make_shared<TextComponent>(mWindow, _("VRAM"), theme->TextSmall.font, mDimColor, ALIGN_LEFT);
	mVramValue = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mTextColor, ALIGN_RIGHT);
	mQuit = std::make_shared<TextComponent>(mWindow, _("QUIT GAME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mResume = std::make_shared<TextComponent>(mWindow, _("RESUME"), theme->Text.font, mTextColor, ALIGN_LEFT);
	mHint = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mHintColor, ALIGN_LEFT);
	mHint->setUppercase(true);
	mHint->setLineSpacing(1.15f);
	mEmptyStates = std::make_shared<TextComponent>(mWindow, _("NO SAVE STATES"), theme->TextSmall.font, mDimColor, ALIGN_LEFT);

	addChild(mTitle.get());
	addChild(mGame.get());
	addChild(mVolumeLabel.get());
	addChild(mVolumeValue.get());
	addChild(mSaveStatesLabel.get());
	addChild(mSaveStatesCount.get());
	addChild(mShortcutsLabel.get());
	addChild(mRamLabel.get());
	addChild(mRamValue.get());
	addChild(mVramLabel.get());
	addChild(mVramValue.get());
	addChild(mQuit.get());
	addChild(mResume.get());
	addChild(mHint.get());
	addChild(mEmptyStates.get());

	for (int i = 0; i < VisibleSaveRows; ++i)
	{
		auto row = std::make_shared<TextComponent>(mWindow, "", theme->TextSmall.font, mTextColor, ALIGN_LEFT);
		mSaveRows.push_back(row);
		addChild(row.get());
		row->setVisible(false);

		auto thumb = std::make_shared<ImageComponent>(mWindow);
		mSaveThumbs.push_back(thumb);
		addChild(thumb.get());
		thumb->setVisible(false);
	}

	for (const Shortcut& shortcut : mShortcuts)
	{
		auto label = std::make_shared<TextComponent>(mWindow, shortcut.label, theme->TextSmall.font, mTextColor, ALIGN_LEFT);
		mShortcutLabels.push_back(label);
		addChild(label.get());
		label->setVisible(false);

		std::vector<std::shared_ptr<ImageComponent>> icons;
		for (const std::string& path : shortcut.icons)
		{
			auto icon = std::make_shared<ImageComponent>(mWindow);
			icon->setImage(path);
			icons.push_back(icon);
			addChild(icon.get());
			icon->setVisible(false);
		}
		mShortcutIcons.push_back(icons);
	}

	mEmptyStates->setVisible(false);

	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	refresh();
	refreshStats();
}

void GuiControlCenter::setSaveStates(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable)
{
	mSaveStates = saveStates;
	mSaveStatesAvailable = saveStatesAvailable;

	mMainRows.clear();
	if (mVolumeAvailable)
		mMainRows.push_back(Row::Volume);
	if (mSaveStatesAvailable)
		mMainRows.push_back(Row::SaveStates);
	mMainRows.push_back(Row::Shortcuts);
	mMainRows.push_back(Row::Quit);
	mMainRows.push_back(Row::Resume);

	if (mPage == Page::SaveStates && !mSaveStatesAvailable)
		mPage = Page::Main;

	if (saveItemCount() == 0)
	{
		mSaveSelected = 0;
		mSaveOffset = 0;
	}
	else
	{
		mSaveSelected = std::clamp(mSaveSelected, 0, saveItemCount() - 1);
		mSaveOffset = std::min(mSaveOffset, mSaveSelected);
	}

	mMainSelected = std::clamp(mMainSelected, 0, mainRowCount() - 1);
	relayout();
	refresh();
}

int GuiControlCenter::visibleSaveRows() const
{
	return std::max(1, std::min(VisibleSaveRows, saveItemCount()));
}

int GuiControlCenter::hintLineCount() const
{
	if (mAwaitingSave)
		return 2;
	if (mConfirmDelete)
		return 1;
	if (mPage == Page::Main)
		return mVolumeAvailable ? 3 : 2;
	if (mPage == Page::SaveStates)
		return 3;

	return 2;
}

void GuiControlCenter::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	relayout();
}

void GuiControlCenter::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	mStatsElapsed += deltaTime;
	if (mStatsElapsed >= 1000)
	{
		mStatsElapsed = 0;
		refreshStats();
	}
}
