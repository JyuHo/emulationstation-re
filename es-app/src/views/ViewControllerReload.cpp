// View and theme reload.
//
// reloadAll() rebuilds the system view and every game list after a theme or
// configuration change, while reloadAllGames() only refreshes the game lists.
// The screen-saver hooks pause video previews while the saver is active.
// Reloads are coalesced through the window's reload callback so a theme
// change does not rebuild the same lists several times in one frame.
#include "views/ViewController.h"
#include "ThemeFileCache.h"

#include "animations/Animation.h"
#include "animations/LambdaAnimation.h"
#include "animations/LaunchAnimation.h"
#include "animations/MoveCameraAnimation.h"
#include "guis/GuiMenu.h"
#include "views/gamelist/DetailedGameListView.h"
#include "views/gamelist/IGameListView.h"
#include "views/gamelist/GridGameListView.h"
#include "views/gamelist/VideoGameListView.h"
#include "views/gamelist/CarouselGameListView.h"
#include "views/SystemView.h"
#include "views/UIModeController.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Scripting.h"
#include "Settings.h"
#include "SystemData.h"
#include "Window.h"
#include "guis/GuiDetectDevice.h"
#include "SystemConf.h"
#include "AudioManager.h"
#include "FileSorts.h"
#include "CollectionSystemManager.h"
#include "guis/GuiImageViewer.h"
#include "guis/GuiRommDownload.h"
#include "guis/GuiRommSaves.h"
#include "guis/GuiRommBios.h"
#include "romm/RommBios.h"
#include "romm/RommCatalog.h"
#include "romm/RommSaves.h"
#include "ApiSystem.h"
#include "guis/GuiMsgBox.h"
#include "utils/ThreadPool.h"
#include <SDL3/SDL_timer.h>
#include "TextToSpeech.h"
#include "VolumeControl.h"
#include "guis/GuiNetPlay.h"
#include "Gamelist.h"

void ViewController::reloadAll(Window* window, bool reloadTheme)
{
	if (reloadTheme)
		Renderer::resetCache();

	Utils::FileSystem::FileSystemCache::reset();

	if (mCurrentView != nullptr)
	{
		ISimpleGameListView* simpleView = dynamic_cast<ISimpleGameListView*>(mCurrentView.get());
		if (simpleView != nullptr)
			simpleView->closePopupContext();

		mCurrentView->onHide();
	}

	ThemeData::setDefaultTheme(nullptr);

	SystemData* system = nullptr;

	if (mState.viewing == SYSTEM_SELECT)
		system = getSelectedSystem();

	int gameListCount = 0;
	// clear all gamelistviews
	std::map<SystemData*, FileData*> cursorMap;
	for (auto it = mGameListViews.cbegin(); it != mGameListViews.cend(); it++)
	{
		gameListCount++;
		cursorMap[it->first] = it->second->getCursor();
	}

	mGameListViews.clear();

	// If preloaded is disabled
	for (auto sys : SystemData::sSystemVector)
		if (cursorMap.find(sys) == cursorMap.end())
			cursorMap[sys] = nullptr;

	if (reloadTheme && cursorMap.size() > 0)
	{
		mCurrentView.reset();
		mSystemListView.reset();
		TextureResource::cleanupTextureResourceCache();

		int processedSystem = 0;
		int systemCount = cursorMap.size();

		Utils::ThreadPool pool;

		for (auto it = cursorMap.cbegin(); it != cursorMap.cend(); it++)
		{
			SystemData* pooledSystem = it->first;
			if (pooledSystem->getTheme() == nullptr)   // Ignore hidden systems
			{
				processedSystem++;
				continue;
			}

			pool.queueWorkItem([pooledSystem, &processedSystem]
			    { 
				pooledSystem->loadTheme();
				pooledSystem->resetFilters();
				processedSystem++; });
		}

		if (window)
		{
			pool.wait([window, &processedSystem, systemCount]
			    {
				int px = processedSystem;
				if (px >= 0 && px < systemCount)
					window->renderSplashScreen(_("Loading theme"), (float)px / (float)systemCount); }, 5);
		}
		else
			pool.wait();
	}

	bool preloadUI = Settings::getInstance()->getBool("PreloadUI");

	if (gameListCount > 0)
	{
		int lastTime = SDL_GetTicks() - 50;

		if (window)
			window->renderSplashScreen(_("Loading gamelists"), 0.0f);

		float idx = 0;
		// load themes, create gamelistviews and reset filters
		for (auto it = cursorMap.cbegin(); it != cursorMap.cend(); it++)
		{
			if (it->second == nullptr)
				continue;

			if (preloadUI)
				getGameListView(it->first)->setCursor(it->second);
			else if (mState.viewing == GAME_LIST)
			{
				if (mState.getSystem() == it->first)
					getGameListView(mState.getSystem())->setCursor(it->second);
			}

			idx++;

			int time = SDL_GetTicks();
			if (window && time - lastTime >= 20)
			{
				lastTime = time;
				window->renderSplashScreen(_("Loading gamelists"), (float)idx / (float)gameListCount);
			}
		}
	}

	if (window != nullptr)
		window->renderSplashScreen(_("Loading..."));

	if (SystemData::sSystemVector.size() > 0)
	{
		for (auto sys : SystemData::sSystemVector)
		{
			auto theme = sys->getTheme();
			if (theme != nullptr)
			{
				ViewController::get()->onThemeChanged(theme);
				break;
			}
		}
	}

	// Rebuild SystemListView
	mSystemListView.reset();
	getSystemListView();

	// update mCurrentView since the pointers changed
	if (mState.viewing == GAME_LIST)
	{
		mCurrentView = getGameListView(mState.getSystem());
		if (mCurrentView != nullptr)
			goToGameList(mState.getSystem(), true);
	}
	else if (mState.viewing == SYSTEM_SELECT && system != nullptr)
	{
		goToSystemView(system);
		mSystemListView->goToSystem(system, false);
		mCurrentView = mSystemListView;
	}
	else
		goToSystemView(SystemData::getFirstVisibleSystem());

	if (reloadTheme)
		ThemeFileCache::getInstance().clear();

	if (mCurrentView != nullptr)
		mCurrentView->onShow();

	updateHelpPrompts();
}

void ViewController::onThemeChanged(const std::shared_ptr<ThemeData>& theme)
{
	Font::OnThemeChanged();
	ThemeData::setDefaultTheme(theme.get());
	mWindow->onThemeChanged(theme);
}

void ViewController::onShow()
{
	if (mCurrentView)
		mCurrentView->onShow();
}

void ViewController::onScreenSaverActivate()
{
	GuiComponent::onScreenSaverActivate();

	if (mCurrentView)
		mCurrentView->onScreenSaverActivate();
}

void ViewController::onScreenSaverDeactivate()
{
	GuiComponent::onScreenSaverDeactivate();

	if (mCurrentView)
		mCurrentView->onScreenSaverDeactivate();
}

void ViewController::reloadAllGames(Window* window, bool deleteCurrentGui, bool doCallExternalTriggers, bool updateGameLists)
{
	if (sInstance == nullptr)
		return;

	bool parseGamelistOnly = Settings::ParseGamelistOnly();
	bool ignoreGamelist = Settings::IgnoreGamelist();
	bool removeMultiDiskContent = Settings::RemoveMultiDiskContent();

	if (updateGameLists)
	{
		Settings::setParseGamelistOnly(false);
		Settings::setIgnoreGamelist(false);
		Settings::setRemoveMultiDiskContent(true);

		Settings::setPackGamelists(parseGamelistOnly);
		Settings::setBuildMultiDiskContentCache(true);
	}

	Utils::FileSystem::FileSystemCache::reset();

	auto viewMode = ViewController::get()->getViewMode();
	auto systemName = ViewController::get()->getSelectedSystem()->getName();

	window->closeSplashScreen();
	window->renderSplashScreen(_("Loading..."));

	if (!deleteCurrentGui)
	{
		GuiComponent* topGui = window->peekGui();
		if (topGui != nullptr)
			window->removeGui(topGui);
	}

	GuiComponent* gui;
	while ((gui = window->peekGui()) != nullptr)
	{
		window->removeGui(gui);

		if (gui != sInstance)
			delete gui;
	}

	ViewController::deinit();

	ViewController::init(window);

	CollectionSystemManager::init(window);
	SystemData::loadConfig(window);

	ViewController::get()->goToSystemView(systemName, true, viewMode);
	ViewController::get()->reloadAll(nullptr, false);   // Avoid reloading themes a second time

	window->closeSplashScreen();
	window->pushGui(ViewController::get());

	if (updateGameLists)
	{
		Settings::setParseGamelistOnly(parseGamelistOnly);
		Settings::setIgnoreGamelist(ignoreGamelist);
		Settings::setRemoveMultiDiskContent(removeMultiDiskContent);
		Settings::setPackGamelists(false);
		Settings::setBuildMultiDiskContentCache(false);
	}
}
