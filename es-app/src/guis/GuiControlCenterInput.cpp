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

bool GuiControlCenter::input(InputConfig* config, Input input)
{
	// The panel holds the pads while it has the focus: hotkey + start still quits the game.
	if (config->isMappedTo("hotkey", input))
	{
		mHotkeyDown = input.value != 0;
		return true;
	}

	if (mHotkeyDown && input.value != 0 && config->isMappedTo("start", input))
	{
		if (mOnQuit)
			mOnQuit();
		close();
		return true;
	}

	if (input.value == 0)
		return true;

	// A/B seemed to reach the game instead of this panel on RetroArch; the debug log
	// shows whether the press arrives here and which action it is mapped to.
	{
		std::string mapped;
		for (const std::string& name : config->getMappedTo(input))
			mapped += (mapped.empty() ? "" : ", ") + name;
		LOG(LogDebug) << "ControlCenter input: " << input.string() << " -> " << (mapped.empty() ? "(unmapped)" : mapped);
	}

	// While the emulator is waiting for its own save chord, the sidebar only accepts a cancel.
	if (mAwaitingSave)
	{
		if (config->isMappedTo("b", input) || config->isMappedTo("select", input) ||
		    (input.type == TYPE_KEY && input.id == SDLK_ESCAPE))
			cancelAwaitingSave();
		return true;
	}

	if (input.type == TYPE_KEY && input.id == SDLK_ESCAPE)
	{
		if (mConfirmDelete)
		{
			mConfirmDelete = false;
			relayout();
			refresh();
		}
		else if (mPage == Page::SaveStates || mPage == Page::Shortcuts)
			backToMain();
		else
			close();
		return true;
	}

	if (mPage == Page::Shortcuts)
	{
		if (config->isMappedLike("up", input))
			moveShortcuts(-1);
		else if (config->isMappedLike("down", input))
			moveShortcuts(1);
		else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
			backToMain();
		else
			return false;

		return true;
	}

	if (mPage == Page::SaveStates)
	{
		// Deletion is confirmed inline: the sidebar stays visible and the menu remains readable.
		if (mConfirmDelete)
		{
			if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
			{
				const int stateIndex = mSaveSelected - (canCreateState() ? 1 : 0);
				mConfirmDelete = false;
				if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()) && mOnDeleteState)
					mOnDeleteState(stateIndex);
				relayout();
				refresh();
			}
			else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
			{
				mConfirmDelete = false;
				relayout();
				refresh();
			}
			return true;
		}

		if (config->isMappedLike("up", input))
			moveSave(-1);
		else if (config->isMappedLike("down", input))
			moveSave(1);
		else if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
			loadSelectedState();
		else if (config->isMappedTo("y", input))
		{
			const int stateIndex = mSaveSelected - (canCreateState() ? 1 : 0);
			if (stateIndex >= 0 && stateIndex < static_cast<int>(mSaveStates.size()))
			{
				mConfirmDelete = true;
				relayout();
				refresh();
			}
		}
		else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
			backToMain();
		else
			return false;

		return true;
	}

	if (config->isMappedLike("up", input))
		moveMain(-1);
	else if (config->isMappedLike("down", input))
		moveMain(1);
	else if (config->isMappedLike("left", input))
		adjust(-5);
	else if (config->isMappedLike("right", input))
		adjust(5);
	else if (config->isMappedTo("a", input) || config->isMappedTo("start", input))
		activate();
	else if (config->isMappedTo("b", input) || config->isMappedTo("select", input))
		close();
	else
		return false;

	return true;
}
