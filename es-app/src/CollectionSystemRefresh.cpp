#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "FileSorts.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include <pugixml/src/pugixml.hpp>
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

void CollectionSystemManager::refreshCollectionSystems(FileData* file)
{
	if (!file->getSystem()->isGameSystem() || file->getType() != GAME)
		return;

	std::map<std::string, CollectionSystemData> allCollections;
	allCollections.insert(mAutoCollectionSystemsData.cbegin(), mAutoCollectionSystemsData.cend());
	allCollections.insert(mCustomCollectionSystemsData.cbegin(), mCustomCollectionSystemsData.cend());

	for (const auto& sys : allCollections)
		updateCollectionSystem(file, sys.second);
}

void CollectionSystemManager::updateCollectionSystem(FileData* file, const CollectionSystemData& sysData)
{
	if (!sysData.isPopulated)
		return;

	// collection files use the full path as key, to avoid clashes
	std::string key = file->getFullPath();

	SystemData* curSys = sysData.system;
	FileData* collectionEntry = curSys->getRootFolder()->FindByPath(key);
	FolderData* rootFolder = curSys->getRootFolder();
	std::string name = curSys->getName();

	auto view = ViewController::get()->getGameListView(curSys, false);

	if (collectionEntry != nullptr)
	{
		// remove from index, so we can re-index metadata after refreshing
		curSys->removeFromIndex(collectionEntry);

		// found and we are removing
		if (name == "favorites" && !file->getFavorite())
		{
			if (view != nullptr)
				view.get()->remove(collectionEntry);
			else
				delete collectionEntry;

			collectionEntry = nullptr;
		}
		else
		{
			// re-index with new metadata
			curSys->addToIndex(collectionEntry);
		}
	}
	else
	{
		// we didn't find it here - we need to check if we should add it
		if ((name == "recent" && file->getMetadata(MetaDataId::PlayCount) > "0" && includeFileInAutoCollections(file)) ||
		    (name == "favorites" && file->getFavorite()))
		{
			auto newGame = new CollectionFileData(file, curSys);
			rootFolder->addChild(newGame);
			curSys->addToIndex(newGame);
		}
	}

	curSys->updateDisplayedGameCount();

	if (name == "recent")
	{
		sortLastPlayed(curSys);
		trimCollectionCount(rootFolder, LAST_PLAYED_MAX);
	}

	if (view != nullptr)
		view->onFileChanged(rootFolder, name == "recent" || collectionEntry == nullptr ? FILE_METADATA_CHANGED : FILE_SORTED);
}

void CollectionSystemManager::sortLastPlayed(SystemData* system)
{
	if (system->getName() != "recent")
		return;

	FolderData* rootFolder = system->getRootFolder();
	system->setSortId(FileSorts::LASTPLAYED_DESCENDING);

	const FileSorts::SortType& sort = FileSorts::getSortTypes().at(system->getSortId());

	std::vector<FileData*>& childs = (std::vector<FileData*>&)rootFolder->getChildren();
	std::sort(childs.begin(), childs.end(), sort.comparisonFunction);
	if (!sort.ascending)
		std::reverse(childs.begin(), childs.end());
}

void CollectionSystemManager::trimCollectionCount(FolderData* rootFolder, int limit)
{
	SystemData* curSys = rootFolder->getSystem();
	std::shared_ptr<IGameListView> listView = ViewController::get()->getGameListView(curSys, false);

	auto& childs = rootFolder->getChildren();
	while ((int)childs.size() > limit)
	{
		CollectionFileData* gameToRemove = (CollectionFileData*)childs.back();
		if (listView != nullptr)
			listView.get()->remove(gameToRemove);
		else
			delete gameToRemove;
	}
}

// deletes all collection files from collection systems related to the source file
void CollectionSystemManager::deleteCollectionFiles(FileData* file)
{
	// collection files use the full path as key, to avoid clashes
	std::string key = file->getFullPath();

	// find games in collection systems
	std::map<std::string, CollectionSystemData> allCollections;
	allCollections.insert(mAutoCollectionSystemsData.cbegin(), mAutoCollectionSystemsData.cend());
	allCollections.insert(mCustomCollectionSystemsData.cbegin(), mCustomCollectionSystemsData.cend());

	for (auto sysDataIt = allCollections.begin(); sysDataIt != allCollections.end(); sysDataIt++)
	{
		if (!sysDataIt->second.isPopulated)
			continue;

		FileData* collectionEntry = (sysDataIt->second.system)->getRootFolder()->FindByPath(key);
		if (collectionEntry == nullptr)
			continue;

		sysDataIt->second.needsSave = true;

		SystemData* systemViewToUpdate = getSystemToView(sysDataIt->second.system);
		if (systemViewToUpdate == nullptr)
			continue;

		auto view = ViewController::get()->getGameListView(systemViewToUpdate, false);
		if (view != nullptr)
			view.get()->remove(collectionEntry);
		else
			delete collectionEntry;
	}
}
