// System view input.
//
// input() routes the pad/keyboard events to the carousel, the quick search
// and the navigation bar. Mouse and action overrides live in the companion
// SystemViewNavigation.cpp file.
#include "views/SystemView.h"

#include "animations/LambdaAnimation.h"
#include "guis/GuiMsgBox.h"
#include "views/UIModeController.h"
#include "views/ViewController.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "LocaleES.h"
#include "ApiSystem.h"
#include "SystemConf.h"
#include "guis/GuiMenu.h"
#include "AudioManager.h"
#include "Log.h"
#include "components/VideoComponent.h"
#include "components/VideoVlcComponent.h"
#include "guis/GuiNetPlay.h"
#include "SystemRandomPlaylist.h"
#include "playlists/M3uPlaylist.h"
#include "CollectionSystemManager.h"
#include "resources/TextureDataManager.h"
#include "guis/GuiTextEditPopup.h"
#include "guis/GuiTextEditPopupKeyboard.h"
#include "TextToSpeech.h"
#include "BindingManager.h"
#include "guis/GuiRetroAchievements.h"
#include "components/CarouselComponent.h"

bool SystemView::input(InputConfig* config, Input input)
{
	if (mYButton.isShortPressed(config, input))
	{
		// Quick search needs the "all games" collection : when the user disabled it, fall back
		// to a random system instead of silently doing nothing.
		if (SystemData::getSystem("all") != nullptr)
			showQuickSearch();
		else
			mCarousel.setCursor(SystemData::getRandomSystem());

		return true;
	}

	// Move selection fast using group (manufacturers)
	if (mCarousel.isCarousel() || mCarousel.isTextList())
	{
		if (input.value != 0)
		{
			auto mCursor = mCarousel.getCursorIndex();

			auto carousel = mCarousel.asCarousel();
			if (carousel != nullptr && carousel->isHorizontalCarousel())
			{
				if (config->isMappedLike("left", input) || config->isMappedLike("l2", input))
				{
					mCarousel.moveSelectionBy(-1);
					return true;
				}
				if (config->isMappedLike("right", input) || config->isMappedLike("r2", input))
				{
					mCarousel.moveSelectionBy(1);
					return true;
				}
				if ((Settings::getInstance()->getBool("QuickSystemSelect") && config->isMappedLike("down", input)) || config->isMappedTo("pagedown", input))
				{
					int cursor = moveCursorFast(true);
					mCarousel.moveSelectionBy(cursor - mCursor);
					return true;
				}
				if ((Settings::getInstance()->getBool("QuickSystemSelect") && config->isMappedLike("up", input)) || config->isMappedTo("pageup", input))
				{
					int cursor = moveCursorFast(false);
					mCarousel.moveSelectionBy(cursor - mCursor);
					return true;
				}
			}
			else
			{
				if (config->isMappedLike("up", input) || config->isMappedLike("l2", input))
				{
					mCarousel.moveSelectionBy(-1);
					return true;
				}
				if (config->isMappedLike("down", input) || config->isMappedLike("r2", input))
				{
					mCarousel.moveSelectionBy(1);
					return true;
				}
				if ((Settings::getInstance()->getBool("QuickSystemSelect") && config->isMappedLike("right", input)) || config->isMappedTo("pagedown", input))
				{
					int cursor = moveCursorFast(true);
					mCarousel.moveSelectionBy(cursor - mCursor);
					return true;
				}
				if ((Settings::getInstance()->getBool("QuickSystemSelect") && config->isMappedLike("left", input)) || config->isMappedTo("pageup", input))
				{
					int cursor = moveCursorFast(false);
					mCarousel.moveSelectionBy(cursor - mCursor);
					return true;
				}
			}
		}
		else
		{
			if (config->isMappedLike("left", input) ||
			    config->isMappedLike("right", input) ||
			    config->isMappedLike("up", input) ||
			    config->isMappedLike("down", input) ||
			    config->isMappedLike("pagedown", input) ||
			    config->isMappedLike("pageup", input) ||
			    config->isMappedLike("l2", input) ||
			    config->isMappedLike("r2", input))
				mCarousel.moveSelectionBy(0);
		}
	}

	if (mCarousel.input(config, input))
		return true;

	if (input.value != 0)
	{
		bool netPlay = SystemData::isNetplayActivated() && SystemConf::getInstance()->getBool("global.netplay");
		if (netPlay && config->isMappedTo("x", input))
		{
			showNetplay();
			return true;
		}

		if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_R && SDL_GetModState() & SDL_KMOD_LCTRL && Settings::getInstance()->getBool("Debug"))
		{
			LOG(LogInfo) << " Reloading all";
			ViewController::get()->reloadAll();
			return true;
		}

#ifdef _ENABLE_FILEMANAGER_
		if (UIModeController::getInstance()->isUIModeFull())
		{
			if (config->getDeviceId() == DEVICE_KEYBOARD && input.value && input.id == SDLK_F1)
			{
				ApiSystem::getInstance()->launchFileManager(mWindow);
				return true;
			}
		}
#endif

		if (config->isMappedTo(BUTTON_OK, input))
		{
			mCarousel.stopScrolling();
			ViewController::get()->goToGameList(getSelected());
			return true;
		}

		if (config->isMappedTo(BUTTON_BACK, input))
		{
			if (showNavigationBar())
				return true;
		}

		if (config->isMappedTo("x", input))
		{
			mCarousel.setCursor(SystemData::getRandomSystem());
			return true;
		}

		if (config->isMappedTo("select", input))
		{
			GuiMenu::openQuitMenu_static(mWindow, true);
			return true;
		}
	}

	return GuiComponent::input(config, input);
}
