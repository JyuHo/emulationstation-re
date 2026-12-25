#include "CollectionSystemManager.h"    // auto collection
#include "CollectionSystemInternal.h"   // auto collection

#include "es_rust.h"
#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"   // auto collection
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"
#include "views/ViewController.h"
#include "FileData.h"          // auto collection
#include "FileSorts.h"         // auto collection
#include "FileFilterIndex.h"   // auto collection
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"   // auto collection
#include "ThemeData.h"
#include "LocaleES.h"
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"   // auto collection
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

using Utils::RustText::view;

void CollectionSystemManager::populateAutoCollection(CollectionSystemData* sysData)   // auto collection
{
	SystemData* newSys = sysData->system;           // auto collection
	CollectionSystemDecl sysDecl = sysData->decl;   // auto collection
	FolderData* rootFolder = newSys->getRootFolder();

	bool hiddenSystemsShowGames = Settings::HiddenSystemsShowGames();                                      // auto collection
	auto hiddenSystems = Utils::String::split(Settings::getInstance()->getString("HiddenSystems"), ';');   // auto collection

	for (auto& system : SystemData::sSystemVector)   // auto collection
	{
		// we won't iterate all collections
		if (!system->isGameSystem() || system->isCollection())   // auto collection
			continue;

		if (!hiddenSystemsShowGames && std::find(hiddenSystems.cbegin(), hiddenSystems.cend(), system->getName()) != hiddenSystems.cend())   // auto collection
			continue;

		if (system->hasPlatformId(PlatformIds::PLATFORM_IGNORE) || system->hasPlatformId(PlatformIds::IMAGEVIEWER))   // auto collection
			continue;

		bool isArcade = system->hasPlatformId(PlatformIds::ARCADE);   // auto collection

		std::vector<std::string> hiddenExts;
		for (const auto& ext : Utils::String::split(Settings::getInstance()->getString(system->getName() + ".HiddenExt"), ';'))   // auto collection
			hiddenExts.push_back("." + Utils::String::toLower(ext));

		std::vector<FileData*> files = system->getRootFolder()->getFilesRecursive(GAME);   // auto collection
		for (auto& game : files)                                                           // auto collection
		{
			if (system->isGroupSystem() && game->getSystem() != system)   // auto collection
				continue;

			if (!includeFileInAutoCollections(game))   // auto collection
				continue;

			if (hiddenExts.size() > 0 && game->getType() == GAME)   // auto collection
			{
				std::string extlow = Utils::String::toLower(Utils::FileSystem::getExtension(game->getFileName()));
				if (std::find(hiddenExts.cbegin(), hiddenExts.cend(), extlow) != hiddenExts.cend())
					continue;
			}

			if (es_collection_has(sysDecl.type, view(sysDecl.themeFolder), std::as_const(*game).getMetadata().fields(), isArcade, Genres::names(), game, FileFilterIndex::hasTrait))
			{
				CollectionFileData* newGame = new CollectionFileData(game, newSys);
				rootFolder->addChild(newGame);
				newSys->addToIndex(newGame);
			}
		}
	}

	if (sysDecl.type == AUTO_LAST_PLAYED)
	{
		sortLastPlayed(newSys);
		trimCollectionCount(rootFolder, LAST_PLAYED_MAX);
	}

	sysData->isPopulated = true;
	updateCollectionFolderMetadata(newSys);
}

// populates a Custom Collection System
