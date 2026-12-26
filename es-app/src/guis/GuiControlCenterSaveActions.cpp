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

// Save-state page actions.
//
// The save page can either load an existing state, delete one, or request a
// new save through the parent callback. The awaiting-save flag keeps the UI
// on the page until the backend reports the new state list, so these helpers
// only flip flags and never block the render thread.
void GuiControlCenter::openSavePage()
{
	mConfirmDelete = false;
	mPage = Page::SaveStates;
	mSaveSelected = 0;
	mSaveOffset = 0;
	relayout();
	refresh();
}

void GuiControlCenter::openShortcutsPage()
{
	mLayout.firstShortcut = 0;
	mPage = Page::Shortcuts;
	relayout();
	refresh();
}

void GuiControlCenter::cancelAwaitingSave()
{
	if (!mAwaitingSave)
		return;

	mAwaitingSave = false;
	if (mOnAwaitSave)
		mOnAwaitSave(false);
	relayout();
	refresh();
}

void GuiControlCenter::finishSaveState(const std::vector<ControlCenterSaveState>& saveStates, bool saveStatesAvailable)
{
	mAwaitingSave = false;
	setSaveStates(saveStates, saveStatesAvailable);
	mPage = Page::SaveStates;
	mSaveSelected = saveStates.empty() ? 0 : 1;
	mSaveOffset = 0;
	relayout();
	refresh();
}

void GuiControlCenter::loadSelectedState()
{
	if (canCreateState() && mSaveSelected == 0)
	{
		if (mSaveStatesCreatable)
		{
			if (mOnCreateState)
				mOnCreateState();
			close();
		}
		else
		{
			mAwaitingSave = true;
			if (mOnAwaitSave)
				mOnAwaitSave(true);
			relayout();
			refresh();
		}
		return;
	}

	const int stateIndex = mSaveSelected - (canCreateState() ? 1 : 0);
	if (stateIndex < 0 || stateIndex >= static_cast<int>(mSaveStates.size()) || mOnLoadState == nullptr)
		return;

	mOnLoadState(stateIndex);
	close();
}
