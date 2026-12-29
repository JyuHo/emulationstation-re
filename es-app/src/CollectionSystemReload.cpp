#include "CollectionSystemManager.h"    // reload
#include "CollectionSystemInternal.h"   // reload

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"   // reload
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "es_rust_collection_systems.h"
#include "views/gamelist/IGameListView.h"   // reload
#include "views/ViewController.h"           // reload
#include "FileData.h"
#include "FileSorts.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"   // reload
#include "ThemeData.h"
#include "LocaleES.h"
#include <fstream>
#include "Gamelist.h"                             // reload
#include "views/gamelist/ISimpleGameListView.h"   // reload
#include "PlatformId.h"                           // reload
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

void CollectionSystemManager::repopulateGameListView(const std::string& collectionName)   // reload
{
	for (auto system : SystemData::sSystemVector)   // reload
	{
		if (!system->isCollection() || system->getName() != collectionName)   // reload
			continue;

		system->updateDisplayedGameCount();   // reload

		auto view = ViewController::get()->getGameListView(system, false);   // reload
		if (view != nullptr)                                                 // reload
			view->repopulate();                                              // reload

		return;   // reload
	}
}

void CollectionSystemManager::reloadCollection(const std::string& collectionName, bool repopulateGamelist)   // reload
{
	auto autoc = mAutoCollectionSystemsData.find(collectionName);   // reload
	if (autoc != mAutoCollectionSystemsData.cend())                 // reload
	{
		if (repopulateGamelist)                       // reload
			repopulateGameListView(collectionName);   // reload

		return;
	}

	auto data = mCustomCollectionSystemsData.find(collectionName);
	if (data == mCustomCollectionSystemsData.cend())
		return;

	if (data->second.filteredIndex != nullptr)
	{
		data->second.isPopulated = false;
		populateCustomCollection(&data->second);

		if (!repopulateGamelist)
			return;

		auto bundle = CollectionSystemManager::get()->getCustomCollectionsBundle();
		for (auto ff : bundle->getRootFolder()->getChildren())
		{
			if (ff->getType() == FOLDER && ff->getName() == collectionName)
			{
				auto view = ViewController::get()->getGameListView(bundle, false);
				if (view != nullptr)
				{
					ViewController::get()->reloadGameListView(bundle);

					ISimpleGameListView* sgview = dynamic_cast<ISimpleGameListView*>(view.get());
					if (sgview != nullptr)
						sgview->moveToFolder((FolderData*)ff);
				}

				return;
			}
		}
	}

	if (repopulateGamelist)
		repopulateGameListView(collectionName);
}

bool CollectionSystemManager::deleteCustomCollection(CollectionSystemData* data)
{
	std::string name = data->system->getName();

	std::string path = getFilteredCollectionPath(name);
	if (!Utils::FileSystem::exists(path))
		path = getCustomCollectionConfigPath(name);

	if (!Utils::FileSystem::exists(path))
		return false;

	std::string others;
	if (es_setting_without(Utils::RustText::view(Settings::getInstance()->getString("CollectionSystemsCustom")), Utils::RustText::view(name), &others, Utils::RustText::append))
		Settings::getInstance()->setString("CollectionSystemsCustom", others);

	auto sys = mCustomCollectionSystemsData.find(name);
	if (sys != mCustomCollectionSystemsData.cend())
		mCustomCollectionSystemsData.erase(sys);

	Utils::FileSystem::removeFile(path);
	return true;
}
