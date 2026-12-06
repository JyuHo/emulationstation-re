#include "CollectionSystemManager.h"    // auto collection
#include "CollectionSystemInternal.h"   // auto collection

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"   // auto collection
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
#include <pugixml/src/pugixml.hpp>
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"   // auto collection
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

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

			bool include = includeFileInAutoCollections(game);   // auto collection
			if (!include)                                        // auto collection
				continue;

			if (hiddenExts.size() > 0 && game->getType() == GAME)   // auto collection
			{
				std::string extlow = Utils::String::toLower(Utils::FileSystem::getExtension(game->getFileName()));
				if (std::find(hiddenExts.cbegin(), hiddenExts.cend(), extlow) != hiddenExts.cend())
					continue;
			}

			switch (sysDecl.type)
			{
			case AUTO_ALL_GAMES:
				break;
			case AUTO_VERTICALARCADE:
				include = game->isVerticalArcadeGame();
				break;
			case AUTO_LIGHTGUN:
				include = game->isLightGunGame();
				break;
			case AUTO_WHEEL:
				include = game->isWheelGame();
				break;
			case AUTO_TRACKBALL:
				include = game->isTrackballGame();
				break;
			case AUTO_SPINNER:
				include = game->isSpinnerGame();
				break;
			case AUTO_RETROACHIEVEMENTS:
				include = game->hasCheevos();
				break;
			case AUTO_LAST_PLAYED:
				include = game->getMetadata(MetaDataId::PlayCount) > "0";
				break;
			case AUTO_NEVER_PLAYED:
				include = !(game->getMetadata(MetaDataId::PlayCount) > "0");
				break;
			case AUTO_FAVORITES:
				// we may still want to add files we don't want in auto collections in "favorites"
				include = game->getFavorite();
				break;
			case AUTO_ARCADE:
				include = isArcade;
				break;
			case AUTO_AT2PLAYERS:
			case AUTO_AT4PLAYERS:
			{
				std::string players = game->getMetadata(MetaDataId::Players);
				if (players.empty())
					include = false;
				else
				{
					auto range = game->parsePlayersRange();

					int val = (sysDecl.type == AUTO_AT2PLAYERS ? 2 : 4);
					include = range.first <= 0 ? (val == range.second) : (range.first <= val && val <= range.second);
				}
			}
			break;

			default:
				if (!sysDecl.isCustom && !sysDecl.displayIfEmpty)
				{
					if (sysDecl.isGenreCollection())
						include = Genres::genreExists(&game->getMetadata(), ((int)sysDecl.type) - 10000);
					else if (sysDecl.isArcadeSubSystem())
						include = isArcade && game->getMetadata(MetaDataId::ArcadeSystemName) == sysDecl.themeFolder;
				}

				break;
			}

			if (include)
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
