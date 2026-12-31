#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "es_rust.h"
#include "es_rust_collection_systems.h"
#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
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
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "GamesFolder.h"
#include "Paths.h"

void CollectionSystemManager::initCustomCollectionSystems()
{
	for (const auto& name : getCollectionsFromConfigFolder())
		addNewCustomCollection(name, false);
}

SystemData* CollectionSystemManager::getArcadeCollection()
{
	CollectionSystemData* allSysData = &mAutoCollectionSystemsData["arcade"];
	if (!allSysData->isPopulated)
		populateAutoCollection(allSysData);

	return allSysData->system;
}

SystemData* CollectionSystemManager::getAllGamesCollection()
{
	CollectionSystemData* allSysData = &mAutoCollectionSystemsData["all"];
	if (!allSysData->isPopulated)
		populateAutoCollection(allSysData);

	return allSysData->system;
}

SystemData* CollectionSystemManager::addNewCustomCollection(const std::string& name, bool needSave)
{
	CollectionSystemDecl decl = mCollectionSystemDeclsIndex[myCollectionsName];
	decl.themeFolder = name;
	decl.name = name;
	decl.longName = name;
	return createNewCollectionEntry(name, decl, true, needSave);
}

// creates a new, empty Collection system, based on the name and declaration
SystemData* CollectionSystemManager::createNewCollectionEntry(const std::string& name, const CollectionSystemDecl& sysDecl, bool index, bool needSave)
{
	SystemMetadata md;
	md.name = name;
	md.fullName = sysDecl.longName;
	md.themeFolder = sysDecl.themeFolder;
	// md.manufacturer = "Collections";
	md.manufacturer = md.hardwareType = sysDecl.isCustom ? "Custom collections" : "Collections";
	md.releaseYear = 0;

	// we parse the auto collection settings list
	const std::string selected = Settings::getInstance()->getString(sysDecl.isCustom ? "CollectionSystemsCustom" : "CollectionSystemsAuto");
	const bool loadThemeIfEnabled = name == myCollectionsName || es_collection_is_enabled(Utils::RustText::view(selected), Utils::RustText::view(name));

	SystemData* newSys = new SystemData(md, mCollectionEnvData, nullptr, true, false, loadThemeIfEnabled);

	CollectionSystemData newCollectionData;
	newCollectionData.system = newSys;
	newCollectionData.decl = sysDecl;
	newCollectionData.isEnabled = false;
	newCollectionData.isPopulated = false;
	newCollectionData.needsSave = false;
	newCollectionData.filteredIndex = nullptr;

	if (index)
	{
		if (!sysDecl.isCustom)
		{
			mAutoCollectionSystemsData[name] = newCollectionData;
		}
		else
		{
			std::string indexPath = getFilteredCollectionPath(name);
			if (Utils::FileSystem::exists(indexPath))
				newCollectionData.filteredIndex = new CollectionFilter();
			else
				newCollectionData.needsSave = needSave;

			mCustomCollectionSystemsData[name] = newCollectionData;
		}
	}

	return newSys;
}

// populates an Automatic Collection System

void CollectionSystemManager::populateCustomCollection(CollectionSystemData* sysData, std::unordered_map<std::string, FileData*>* pMap)
{
	SystemData* newSys = sysData->system;
	sysData->isPopulated = true;
	CollectionSystemDecl sysDecl = sysData->decl;

	const std::string hiddenSystems = Settings::getInstance()->getString("HiddenSystems");
	const bool hiddenSystemsShowGames = Settings::HiddenSystemsShowGames();

	if (sysData->filteredIndex != nullptr)
	{
		sysData->filteredIndex->resetIndex();

		FolderData* rootFolder = newSys->getRootFolder();
		rootFolder->clear();

		std::string indexPath = getFilteredCollectionPath(newSys->getName());
		if (sysData->filteredIndex->load(indexPath))
		{
			FolderData* folder = getAllGamesCollection()->getRootFolder();

			std::vector<FileData*> games = folder->getFilesRecursive(GAME);
			for (auto game : games)
			{
				if (sysData->filteredIndex->isSystemSelected(game->getSystemName()))
					sysData->filteredIndex->addToIndex(game);

				if (sysData->filteredIndex->showFile(game))
				{
					if (es_collection_hidden_system(Utils::RustText::view(hiddenSystems), hiddenSystemsShowGames, Utils::RustText::view(game->getSystemName())))
						continue;

					CollectionFileData* newGame = new CollectionFileData(game, newSys);
					rootFolder->addChild(newGame);
				}
			}
		}

		updateCollectionFolderMetadata(newSys);
		return;
	}

	std::string path = getCustomCollectionConfigPath(newSys->getName());

	if (!Utils::FileSystem::exists(path))
	{
		LOG(LogInfo) << "Couldn't find custom collection config file at " << path;
		return;
	}
	LOG(LogInfo) << "Loading custom collection config file at " << path;

	FolderData* rootFolder = newSys->getRootFolder();

	FolderData* folder = getAllGamesCollection()->getRootFolder();

	std::unordered_map<std::string, FileData*> map;

	if (pMap == nullptr && folder != nullptr)
	{
		folder->createChildrenByFilenameMap(map);
		pMap = &map;
	}

	// iterate list of files in config file
	std::vector<std::string> gameKeys;
	es_collection_games(Utils::RustText::view(Utils::FileSystem::readAllText(path)), &gameKeys, Utils::RustText::addItem);
	for (std::string& gameKey : gameKeys)
	{
		gameKey = GamesFolder::gameOfLine(gameKey);

		std::unordered_map<std::string, FileData*>::const_iterator it = pMap->find(gameKey);
		if (it != pMap->cend())
		{
			if (es_collection_hidden_system(Utils::RustText::view(hiddenSystems), hiddenSystemsShowGames, Utils::RustText::view(it->second->getSystemName())))
				continue;

			CollectionFileData* newGame = new CollectionFileData(it->second, newSys);
			rootFolder->addChild(newGame);
			newSys->addToIndex(newGame);
		}
		else
		{
			LOG(LogInfo) << "Couldn't find game referenced at '" << gameKey << "' for system config '" << path << "'";
		}
	}
	updateCollectionFolderMetadata(newSys);
}

/* Handle System View removal and insertion of Collections */
