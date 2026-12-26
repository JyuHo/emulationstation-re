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

// Control center input actions.
//
// Each action mutates the selection or the current page and then asks the
// refresh helper to rebuild the visible labels. Actions that close the
// dialog (resume, save-state creation) stay here so the input dispatcher
// has a single place to call; heavier save-state handling lives in the
// companion GuiControlCenterSaveActions.cpp file.
void GuiControlCenter::moveMain(int delta)
{
	mMainSelected = (mMainSelected + delta + mainRowCount()) % mainRowCount();
	refresh();
}

void GuiControlCenter::moveSave(int delta)
{
	const int count = saveItemCount();
	if (count <= 0)
		return;

	mSaveSelected = (mSaveSelected + delta + count) % count;
	refresh();
}

void GuiControlCenter::moveShortcuts(int delta)
{
	const int maximum = std::max(0, shortcutCount() - mLayout.seenShortcuts);
	mLayout.firstShortcut = std::clamp(mLayout.firstShortcut + delta, 0, maximum);
	relayout();
	refresh();
}

void GuiControlCenter::adjust(int delta)
{
	if (!mVolumeAvailable || mainRowAt(mMainSelected) != Row::Volume)
		return;

	mVolume = std::clamp(mVolume + delta, 0, 100);
	if (mVolume > 0)
		mRestoreVolume = mVolume;
	if (mOnVolume)
		mOnVolume(mVolume);
	refresh();
}

void GuiControlCenter::activate()
{
	switch (mainRowAt(mMainSelected))
	{
	case Row::Volume:
		if (!mVolumeAvailable)
			return;

		mVolume = mVolume > 0 ? 0 : mRestoreVolume;
		if (mOnVolume)
			mOnVolume(mVolume);
		refresh();
		break;

	case Row::SaveStates:
		openSavePage();
		break;

	case Row::Shortcuts:
		openShortcutsPage();
		break;

	case Row::Quit:
		if (mOnQuit)
			mOnQuit();
		close();
		break;

	case Row::Resume:
		close();
		break;
	}
}

void GuiControlCenter::backToMain()
{
	mConfirmDelete = false;
	mAwaitingSave = false;
	mPage = Page::Main;
	relayout();
	refresh();
}
std::vector<HelpPrompt> GuiControlCenter::getHelpPrompts()
{
	if (mPage == Page::Shortcuts)
	{
		std::vector<HelpPrompt> prompts;
		prompts.push_back(HelpPrompt("b", _("BACK")));
		return prompts;
	}

	if (mPage == Page::SaveStates)
	{
		std::vector<HelpPrompt> prompts;
		if (mAwaitingSave)
		{
			prompts.push_back(HelpPrompt("b", _("CANCEL")));
			return prompts;
		}
		prompts.push_back(HelpPrompt("up/down", _("SELECT")));
		prompts.push_back(HelpPrompt("a", _("LOAD STATE")));
		prompts.push_back(HelpPrompt("y", _("DELETE")));
		prompts.push_back(HelpPrompt("b", _("BACK")));
		return prompts;
	}

	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt("up/down", _("NAVIGATE")));
	if (mVolumeAvailable)
		prompts.push_back(HelpPrompt("left/right", _("VOLUME")));
	prompts.push_back(HelpPrompt("a", _("SELECT")));
	prompts.push_back(HelpPrompt("b", _("RESUME")));
	return prompts;
}
