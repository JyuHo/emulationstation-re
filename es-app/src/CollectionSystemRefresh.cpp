#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "es_rust_collection_systems.h"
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
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

using Utils::RustText::view;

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

	auto listView = ViewController::get()->getGameListView(curSys, false);

	const std::string played = file->getMetadata(MetaDataId::PlayCount);
	switch (es_collection_follow(view(name), collectionEntry != nullptr, file->getFavorite(), view(played), includeFileInAutoCollections(file)))
	{
	case ES_COLLECTION_UPDATE:
		// remove from index, so we can re-index the new metadata
		curSys->removeFromIndex(collectionEntry);
		curSys->addToIndex(collectionEntry);
		break;
	case ES_COLLECTION_REMOVE:
		curSys->removeFromIndex(collectionEntry);
		if (listView != nullptr)
			listView->remove(collectionEntry);
		else
			delete collectionEntry;
		collectionEntry = nullptr;
		break;
	case ES_COLLECTION_ADD:
	{
		auto newGame = new CollectionFileData(file, curSys);
		rootFolder->addChild(newGame);
		curSys->addToIndex(newGame);
		break;
	}
	case ES_COLLECTION_SAME:
		break;
	}

	curSys->updateDisplayedGameCount();

	if (name == "recent")
	{
		sortLastPlayed(curSys);
		trimCollectionCount(rootFolder, es_collection_last_played_max());
	}

	if (listView != nullptr)
		listView->onFileChanged(rootFolder, name == "recent" || collectionEntry == nullptr ? FILE_METADATA_CHANGED : FILE_SORTED);
}

void CollectionSystemManager::sortLastPlayed(SystemData* system)
{
	if (system->getName() != "recent")
		return;

	FolderData* rootFolder = system->getRootFolder();
	system->setSortId(FileSorts::LASTPLAYED_DESCENDING);

	std::vector<FileData*> games = rootFolder->getChildren();
	FileSorts::sort(games, system->getSortId(), {});
	rootFolder->setChildrenOrder(games);
}

void CollectionSystemManager::trimCollectionCount(FolderData* rootFolder, int limit)
{
	SystemData* curSys = rootFolder->getSystem();
	std::shared_ptr<IGameListView> listView = ViewController::get()->getGameListView(curSys, false);

	const auto games = rootFolder->getChildren();
	const size_t keep = es_collection_kept_games(games.size(), limit);
	for (size_t count = games.size(); count > keep; --count)
	{
		CollectionFileData* gameToRemove = (CollectionFileData*)games[count - 1];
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
