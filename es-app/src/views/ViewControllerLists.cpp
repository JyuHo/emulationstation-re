// Game list and system view creation.
//
// Builds the game list view matching the system's configured view type, keeps
// one instance per system, and reloads its theme when the global theme
// changes. Popup game lists are created on demand for collection pickers.
// The list type is resolved from the system theme (basic, detailed, grid,
// video or carousel), with the basic list kept as the safe fallback.
#include "views/ViewController.h"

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
#include "es_rust_ui_finish.h"

void ViewController::removeGameListView(SystemData* system)
{
	// if we already made one, return that one
	auto exists = mGameListViews.find(system);
	if (exists != mGameListViews.cend())
	{
		exists->second.reset();
		mGameListViews.erase(system);
	}
}

std::shared_ptr<SystemView> ViewController::getSystemListView()
{
	// if we already made one, return that one
	if (mSystemListView)
		return mSystemListView;

	mSystemListView = std::shared_ptr<SystemView>(new SystemView(mWindow));
	addChild(mSystemListView.get());
	mSystemListView->setPosition(0, (float)Renderer::getScreenHeight());
	return mSystemListView;
}

void ViewController::preload()
{
	bool preloadUI = Settings::getInstance()->getBool("PreloadUI");
	if (!preloadUI)
		return;

	mWindow->renderSplashScreen(_("Preloading UI"), 0);
	getSystemListView();

	bool splash = preloadUI && Settings::getInstance()->getBool("SplashScreen") && Settings::getInstance()->getBool("SplashScreenProgress");

	std::vector<EsPreloadSystem> systems;
	systems.reserve(SystemData::sSystemVector.size());
	for (auto system : SystemData::sSystemVector)
		systems.push_back({ system->isGroupChildSystem(), system->isVisible() });

	struct PreloadContext
	{
		ViewController* self;
		Window* window;
	} context = { this, mWindow };

	es_view_preload_plan(systems.data(), systems.size(), splash, &context, [](void* out, size_t index, bool load, bool hasProgress, float progress)
	    {
		auto* page = static_cast<PreloadContext*>(out);
		if (!load)
			return;

		if (hasProgress)
			page->window->renderSplashScreen(_("Preloading UI"), progress);

		SystemData* system = SystemData::sSystemVector[index];
		system->resetFilters();
		page->self->getGameListView(system); });
}

void ViewController::reloadSystemListViewTheme(SystemData* system)
{
	if (mSystemListView == nullptr)
		return;

	mSystemListView->reloadTheme(system);
}

void ViewController::reloadGameListView(IGameListView* view)
{
	if (view == nullptr)
		return;

	Vector3f position = view->getPosition();

	bool isCurrent = mCurrentView != nullptr && mCurrentView.get() == view;
	if (isCurrent)
	{
		mCurrentView->onHide();
		mCurrentView = nullptr;
	}

	for (auto it = mGameListViews.cbegin(); it != mGameListViews.cend(); it++)
	{
		if (it->second.get() != view)
			continue;

		SystemData* system = it->first;

		std::string cursorPath;
		FileData* cursor = view->getCursor();
		if (cursor != nullptr && !cursor->isPlaceHolder())
			cursorPath = cursor->getPath();

		mGameListViews.erase(it);

		system->setUIModeFilters();
		system->updateDisplayedGameCount();

		std::shared_ptr<IGameListView> newView = getGameListView(system);
		if (isCurrent)
		{
			mCurrentView = newView;
			mCurrentView->setPosition(position);

			ISimpleGameListView* view = dynamic_cast<ISimpleGameListView*>(newView.get());
			if (view != nullptr)
			{
				if (!cursorPath.empty())
				{
					for (auto file : system->getRootFolder()->getFilesRecursive(GAME, true))
					{
						if (file->getPath() == cursorPath)
						{
							newView->setCursor(file);
							break;
						}
					}
				}
			}
		}

		break;
	}

	// Redisplay the current view
	if (mCurrentView)
	{
		if (isCurrent)
			mCurrentView->onShow();

		updateHelpPrompts();
	}
}
