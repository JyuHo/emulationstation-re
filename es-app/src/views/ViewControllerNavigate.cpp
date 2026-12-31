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
#include "utils/RustText.h"
#include "es_rust.h"
#include "es_rust_ui_final_views.h"

bool ViewController::goToGameList(const std::string& systemName, bool forceImmediate)
{
	auto system = SystemData::getSystem(systemName);
	if (system != nullptr && !system->isGroupChildSystem())
	{
		goToGameList(system, forceImmediate);
		return true;
	}

	return false;
}

void ViewController::goToGameList(SystemData* system, bool forceImmediate)
{
	if (system == nullptr)
		return;

	SystemData* destinationSystem = system;
	FolderData* collectionFolder = nullptr;

	if (system->isCollection())
	{
		SystemData* bundle = CollectionSystemManager::get()->getCustomCollectionsBundle();
		if (bundle != nullptr)
		{
			const auto& children = bundle->getRootFolder()->getChildren();
			std::vector<std::string> names;
			names.reserve(children.size());
			for (const auto& child : children)
				names.push_back(child->getName());
			std::vector<EsFinalCollectionChild> entries;
			entries.reserve(children.size());
			for (size_t i = 0; i < children.size(); i++)
				entries.push_back({ Utils::RustText::view(names[i]), children[i]->getType() == FOLDER });

			const int index = es_final_collection_child(Utils::RustText::view(system->getName()), entries.data(), entries.size());
			if (index >= 0)
			{
				collectionFolder = (FolderData*)children.at(index);
				destinationSystem = bundle;
			}
		}
	}

	std::shared_ptr<IGameListView> view = getGameListView(destinationSystem);

	if (mState.viewing == SYSTEM_SELECT)
	{
		// move system list
		auto sysList = getSystemListView();
		float offX = sysList->getPosition().x();
		sysList->setPosition(view->getPosition().x(), sysList->getPosition().y());
		offX = sysList->getPosition().x() - offX;
		es_stage_follow(mStage.get(), offX);
	}
	else if (mState.viewing == GAME_LIST && mState.system != nullptr)
	{
		// Realign current view to center
		auto currentView = getGameListView(mState.system, false);
		if (currentView != nullptr)
		{
			const auto& systems = SystemData::sSystemVector;
			const int count = std::count_if(systems.cbegin(), systems.cend(), [](SystemData* sys)
			    { return sys->isVisible(); });

			const int turn = es_game_lists_turn(std::max(0, getSystemId(destinationSystem)), count);
			if (turn != 0)
			{
				for (const auto& gameList : mGameListViews)
				{
					const int id = getSystemId(gameList.first);
					if (id >= 0)
						gameList.second->setPosition(es_final_placed_index(id, turn, count) * (float)Renderer::getScreenWidth(),
						    (float)Renderer::getScreenHeight() * 2);
				}

				es_stage_put(mStage.get(), currentView->getPosition().x());
			}
		}
	}

	mState.viewing = GAME_LIST;
	mState.system = destinationSystem;

	if (collectionFolder != nullptr)
	{
		ISimpleGameListView* simpleView = dynamic_cast<ISimpleGameListView*>(view.get());
		if (simpleView != nullptr)
			simpleView->moveToFolder(collectionFolder);
	}

	if (AudioManager::isInitialized())
		AudioManager::getInstance()->changePlaylist(system->getTheme());

	mDeferPlayViewTransitionTo = nullptr;

	if (es_final_immediate_transition(forceImmediate, Utils::RustText::view(Settings::TransitionStyle())))
	{
		if (mCurrentView)
			mCurrentView->onHide();

		mCurrentView = view;
		playViewTransition();
	}
	else
	{
		es_stage_stop(mStage.get());
		mDeferPlayViewTransitionTo = view;
	}
}
