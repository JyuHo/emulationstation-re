// System view.
//
// The system view owns the carousel, the selected system info box and the
// per-system extras. This file keeps the object lifecycle, entry population
// and small accessors; theme loading, input, cursor animation, rendering and
// extra-component management live in the companion SystemView*.cpp files.
//
// populate() rebuilds the carousel entries from the configured systems and
// re-applies the current theme to each entry.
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
#include "watchers/NetworkStateWatcher.h"

SystemView::SystemView(Window* window)
    : GuiComponent(window),
      mSystemInfo(window, _("SYSTEM INFO"), Font::get(FONT_SIZE_SMALL), 0x33333300, ALIGN_CENTER),
      mViewNeedsReload(true), mYButton("y")
{
	mExtraTransitionSpeed = 500.0f;
	mExtraTransitionHorizontal = false;

	mCamOffset = 0;
	mExtrasCamOffset = 0;
	mExtrasFadeOpacity = 0.0f;
	mExtrasFadeMove = 0.0f;
	mScreensaverActive = false;
	mDisable = false;
	mLastCursor = 0;
	mExtrasFadeOldCursor = -1;

	mSystemInfoDelay = 2000;
	mSystemInfoCountOnly = false;

	mLockCamOffsetChanges = false;
	mLockExtraChanges = false;
	mPressedCursor = -1;
	mPressedPoint = Vector2i(-1, -1);

	setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
	mCarousel.attach(newCarousel());   // it stays when no system gives a theme: ES has no game
	populate();
	WatchersManager::RegisterNotify(this);
}

SystemView::~SystemView()
{
	WatchersManager::UnregisterNotify(this);
	mCarousel.attach(nullptr);

	for (auto sb : mStaticBackgrounds)
		delete sb;

	mStaticBackgrounds.clear();
	clearEntries();
}

void SystemView::clearEntries()
{
	for (auto& entry : mEntries)
	{
		setExtraRequired(entry, false);

		for (auto extra : entry.backgroundExtras)
			delete extra;

		entry.backgroundExtras.clear();
	}

	mEntries.clear();
	mCarousel.clear();
}

void SystemView::populate()
{
	TextureLoader::paused = true;

	clearEntries();

	for (auto system : SystemData::sSystemVector)
	{
		const std::shared_ptr<ThemeData>& theme = system->getTheme();
		if (theme == nullptr)
			continue;

		if (mViewNeedsReload)
			getViewElements(theme);

		if (system->isVisible())
		{
			mCarousel.add(system->getName(), system, true);
			loadExtras(system);

			auto carousel = mCarousel.asCarousel();
			if (carousel)
			{
				auto logo = carousel->getLogo(mCarousel.size() - 1);
				if (logo)
					ensureTexture(logo.get(), TextureLoadMode::STANDARD);
			}
		}
	}

	TextureLoader::paused = false;

	if (mEntries.size() == 0)
	{
		// Something is wrong, there is not a single system to show, check if UI mode is not full
		if (!UIModeController::getInstance()->isUIModeFull())
		{
			Settings::getInstance()->setString("UIMode", "Full");
			mWindow->pushGui(new GuiMsgBox(mWindow, "The selected UI mode has nothing to show,\n returning to UI mode: FULL", "OK", nullptr));
		}

		if (Settings::getInstance()->setString("HiddenSystems", ""))
		{
			Settings::getInstance()->saveFile();

			// refresh GUI
			populate();
			mWindow->pushGui(new GuiMsgBox(mWindow, _("ERROR: EVERY SYSTEM IS HIDDEN, RE-DISPLAYING ALL OF THEM NOW"), _("OK"), nullptr));
		}

		return;
	}

	auto grid = mCarousel.asGrid();
	if (grid)
		grid->preloadTiles();
}

void SystemView::goToSystem(SystemData* system, bool animate)
{
	mLastCursor = -1;
	mCarousel.setCursor(system);

	if (mLastCursor == -1)
		onCursorChanged(CURSOR_STOPPED);

	if (!animate)
	{
		finishAnimation(0);
		finishAnimation(1);
		finishAnimation(2);

		mCarousel.finishAnimation(0);
	}
}

SystemData* SystemView::getSelected()
{
	return mCarousel.getSelected();
	// return dynamic_cast<SystemData*>(mCarousel.getActiveObject());
}

void SystemView::onShow()
{
	GuiComponent::onShow();

	mCarousel.onShow();

	activateExtras(mCarousel.getCursorIndex());

	for (auto sb : mStaticBackgrounds)
		sb->onShow();

	if (getSelected() != nullptr)
		TextToSpeech::getInstance()->say(getSelected()->getFullName());
}

void SystemView::onHide()
{
	GuiComponent::onHide();

	mCarousel.onHide();

	updateExtras([](GuiComponent* p)
	    { p->onHide(); });

	for (auto sb : mStaticBackgrounds)
		sb->onHide();
}

void SystemView::onScreenSaverActivate()
{
	mScreensaverActive = true;
	updateExtras([](GuiComponent* p)
	    { p->onScreenSaverActivate(); });

	for (auto sb : mStaticBackgrounds)
		sb->onScreenSaverActivate();
}

void SystemView::onScreenSaverDeactivate()
{
	mScreensaverActive = false;
	updateExtras([](GuiComponent* p)
	    { p->onScreenSaverDeactivate(); });

	for (auto sb : mStaticBackgrounds)
		sb->onScreenSaverDeactivate();
}

void SystemView::topWindow(bool isTop)
{
	mDisable = !isTop;
	updateExtras([isTop](GuiComponent* p)
	    { p->topWindow(isTop); });

	for (auto sb : mStaticBackgrounds)
		sb->topWindow(isTop);
}

SystemData* SystemView::getActiveSystem()
{
	int mCursor = mCarousel.getCursorIndex();
	if (mCursor < 0 || mCursor >= (int)mEntries.size())
		return nullptr;

	return mEntries[mCursor].object;
}

int SystemView::getCursorIndex()
{
	return mCarousel.getCursorIndex();
}

int SystemView::size()
{
	return mCarousel.size();
}

SystemData* SystemView::getSelectedSystem()
{
	if (mCarousel.size() == 0)
		return nullptr;

	return mCarousel.getSelected();
}

std::vector<SystemData*> SystemView::getObjects()
{
	return mCarousel.getObjects();
}
