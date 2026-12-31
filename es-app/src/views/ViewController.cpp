// View controller.
//
// Owns the single system/game view tree, remembers the last selected system
// and game, and drives transitions between the system view and the game list.
// Launching, list creation, input dispatch and reload logic live in the
// companion ViewController*.cpp files.
//
// The singleton is created by init() and released by deinit(); saveState()
// persists the current selection for the next start.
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
#include "utils/RustText.h"
#include "es_rust_ui_views.h"
#include <SDL3/SDL_timer.h>

#include <utility>
#include "TextToSpeech.h"
#include "VolumeControl.h"
#include "guis/GuiNetPlay.h"
#include "Gamelist.h"

ViewController* ViewController::sInstance = nullptr;

ViewController* ViewController::get()
{
	return sInstance;
}

void ViewController::deinit()
{
	if (sInstance != nullptr)
		delete sInstance;

	sInstance = nullptr;
}

void ViewController::init(Window* window)
{
	if (sInstance != nullptr)
		delete sInstance;

	sInstance = new ViewController(window);
}

void ViewController::saveState()
{
	if (sInstance == nullptr)
		return;

	if (Settings::getInstance()->getString("StartupSystem") != "lastsystem")
		return;

	SystemData* activeSystem = nullptr;

	if (sInstance->mState.viewing == GAME_LIST)
		activeSystem = sInstance->mState.getSystem();
	else if (sInstance->mState.viewing == SYSTEM_SELECT)
		activeSystem = sInstance->mSystemListView->getActiveSystem();

	if (activeSystem != nullptr)
	{
		if (Settings::getInstance()->setString("LastSystem", activeSystem->getName()))
			Settings::getInstance()->saveFile();
	}
}

ViewController::ViewController(Window* window)
    : GuiComponent(window), mCurrentView(nullptr), mStage(es_stage_new(), es_stage_free), mSeen(*es_stage_seen(mStage.get()))
{
	mSystemListView = nullptr;
	mState.viewing = NOTHING;
	mState.system = nullptr;
}

ViewController::~ViewController()
{
	ISimpleGameListView* simpleView = dynamic_cast<ISimpleGameListView*>(mCurrentView.get());
	if (simpleView != nullptr)
		simpleView->closePopupContext();

	sInstance = nullptr;
}

void ViewController::goToStart(bool forceImmediate)
{
	const bool startOnGamelist = Settings::getInstance()->getBool("StartupOnGameList");

	// If specific system is requested, go directly to the game list
	std::string requestedSystem;
	es_view_startup_system(Utils::RustText::view(Settings::getInstance()->getString("StartupSystem")),
	    Utils::RustText::view(Settings::getInstance()->getString("LastSystem")), &requestedSystem, Utils::RustText::append);

	SystemData* system = nullptr;
	if (es_view_start_candidate(Utils::RustText::view(requestedSystem)))
		system = SystemData::getSystem(requestedSystem);

	const EsStartChoice start = es_view_start(Utils::RustText::view(requestedSystem), system != nullptr,
	    system != nullptr && system->isGroupChildSystem(), startOnGamelist);

	if (start.system == EsStartSystem::Requested)
	{
		if (start.view == EsStartView::GameList)
			goToGameList(system, forceImmediate);
		else
			goToSystemView(system, forceImmediate);

		return;
	}

	if (start.view == EsStartView::GameList)
		goToGameList(SystemData::getFirstVisibleSystem(), forceImmediate);
	else
		goToSystemView(SystemData::getFirstVisibleSystem());
}

void ViewController::ReloadAndGoToStart()
{
	ViewController::reloadAllGames(mWindow, true);
	ViewController::get()->goToStart(true);
}

int ViewController::getSystemId(SystemData* system)
{
	int id = 0;
	for (auto sys : SystemData::sSystemVector)
	{
		if (!sys->isVisible())
			continue;

		if (system == sys)
			return id;

		id++;
	}

	return -1;
}

void ViewController::goToSystemView(std::string& systemName, bool forceImmediate, ViewController::ViewMode mode)
{
	auto system = SystemData::getSystem(systemName);
	if (system != nullptr)
	{
		if (mode == ViewController::ViewMode::GAME_LIST)
			goToGameList(system, forceImmediate);
		else
			goToSystemView(system, forceImmediate);
	}
}

void ViewController::goToSystemView(SystemData* system, bool forceImmediate)
{
	SystemData* dest = system;

	int systemId = getSystemId(dest);

	SystemData* bundle = system->isCollection() ? CollectionSystemManager::get()->getCustomCollectionsBundle() : nullptr;
	if (es_view_destination_is_bundle(system->isCollection(), bundle != nullptr, systemId))
		dest = bundle;

	// Tell any current view it's about to be hidden
	if (mCurrentView)
		mCurrentView->onHide();

	// Realign system view
	auto systemList = getSystemListView();
	systemList->setPosition(systemId * (float)Renderer::getScreenWidth(), systemList->getPosition().y());

	// Realign every gamelist views
	for (const auto& gameList : mGameListViews)
	{
		int id = getSystemId(gameList.first);
		gameList.second->setPosition(id * (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight() * 2);
	}

	// Realign translation
	es_stage_put(mStage.get(), systemId * (float)Renderer::getScreenWidth());

	mState.viewing = SYSTEM_SELECT;
	mState.system = dest;

	Scripting::fireEvent("system-selected", dest->getName());

	systemList->goToSystem(dest, false);

	mCurrentView = systemList;

	playViewTransition();
}

void ViewController::goToNextGameList()
{
	assert(mState.viewing == GAME_LIST);
	SystemData* system = getState().getSystem();
	assert(system);
	goToGameList(system->getNext());
}

void ViewController::goToPrevGameList()
{
	assert(mState.viewing == GAME_LIST);
	SystemData* system = getState().getSystem();
	assert(system);
	goToGameList(system->getPrev());
}

SystemData* ViewController::getSelectedSystem()
{
	if (mState.viewing == SYSTEM_SELECT)
	{
		if (SystemData* system = mSystemListView->getSelectedSystem())
			return system;
	}

	return mState.getSystem();
}

ViewController::ViewMode ViewController::getViewMode()
{
	return mState.viewing;
}

void ViewController::setActiveView(std::shared_ptr<GuiComponent> view)
{
	if (mCurrentView != nullptr)
	{
		mCurrentView->topWindow(false);
		mCurrentView->onHide();
	}

	mCurrentView = std::move(view);
	mCurrentView->onShow();
	mCurrentView->topWindow(true);
}
