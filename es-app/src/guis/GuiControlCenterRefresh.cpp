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

// Control center refresh helpers.
//
// Refresh walks the visible rows, applies the selected/unselected colors and
// writes the current values into the text components. It deliberately keeps
// no state of its own: callers change the model then call refresh so the UI
// always follows the same path.
void GuiControlCenter::refresh()
{
	mVolume = std::clamp(mVolume, 0, 100);
	mVolumeValue->setText(std::to_string(mVolume) + "%");
	mSaveStatesCount->setText(std::to_string(mSaveStates.size()));

	if (mPage == Page::Main)
	{
		mMainSelected = std::clamp(mMainSelected, 0, mainRowCount() - 1);
		mTitle->setColor(mTitleColor);
		mHint->setColor(mHintColor);
		mTitle->setText(_("CONTROL CENTER"));
		mHint->setText(mVolumeAvailable
		        ? _("UP/DOWN  NAVIGATE\nLEFT/RIGHT  VOLUME\nA  SELECT   B  RESUME")
		        : _("UP/DOWN  NAVIGATE\nA  SELECT   B  RESUME"));
		mSaveStatesLabel->setText(_("SAVE STATES"));

		for (int i = 0; i < mainRowCount(); ++i)
		{
			const unsigned int color = i == mMainSelected ? mSelectedColor : mTextColor;
			switch (mainRowAt(i))
			{
			case Row::Volume:
				mVolumeLabel->setColor(color);
				mVolumeValue->setColor(color);
				break;
			case Row::SaveStates:
				mSaveStatesLabel->setColor(color);
				mSaveStatesCount->setColor(i == mMainSelected ? mSelectedColor : mDimColor);
				break;
			case Row::Shortcuts:
				mShortcutsLabel->setColor(color);
				break;
			case Row::Quit:
				mQuit->setColor(color);
				break;
			case Row::Resume:
				mResume->setColor(color);
				break;
			}
		}
	}
	else if (mPage == Page::Shortcuts)
	{
		mTitle->setText(_("SHORTCUTS"));
		mTitle->setColor(mTitleColor);
		mHint->setColor(mHintColor);
		mHint->setText(_("UP/DOWN  SCROLL\nB  BACK"));
	}
	else
	{
		if (mAwaitingSave)
		{
			mTitle->setText(_("SAVE STATE"));
			mTitle->setColor(mTitleColor);
			mHint->setText(_("PRESS HOTKEY + Y TO SAVE\nB  CANCEL"));
			mHint->setColor(mHintColor);
		}
		else if (mConfirmDelete)
		{
			mTitle->setText(_("DELETE SAVE STATE?"));
			mTitle->setColor(mWarningColor);
			mHint->setText(_("A  DELETE   B  CANCEL"));
			mHint->setColor(mWarningColor);
		}
		else
		{
			mTitle->setText(_("SAVE STATES"));
			mTitle->setColor(mTitleColor);
			mHint->setText(_("UP/DOWN  SELECT\nA  LOAD/CREATE\nY  DELETE   B  BACK"));
			mHint->setColor(mHintColor);
		}

		refreshSaveRows();
	}
}
