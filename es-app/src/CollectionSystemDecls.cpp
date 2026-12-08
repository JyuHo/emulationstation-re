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

std::vector<CollectionSystemDecl> CollectionSystemManager::getSystemDecls()
{
	CollectionSystemDecl systemDecls[] = {
#include "CollectionSystemDecls.inc"
	};

	auto ret = std::vector<CollectionSystemDecl>(systemDecls, systemDecls + sizeof(systemDecls) / sizeof(systemDecls[0]));

	// Per Genre collections
	for (auto genre : Genres::getGameGenres())
	{
		if (genre->parentId != 0)
			continue;

		if (genre->id == GENRE_LIGHTGUN)   // see AUTO_LIGHTGUN instead
			continue;

		if (genre->id == GENRE_WHEEL)   // see AUTO_WHEEL instead
			continue;

		if (genre->id == GENRE_TRACKBALL)   // see AUTO_TRACKBALL instead
			continue;

		if (genre->id == GENRE_SPINNER)   // see AUTO_SPINNER instead
			continue;

		std::string shortName = genre->parent == nullptr ? genre->nom_en : genre->parent->nom_en + "_" + genre->nom_en;
		shortName = Utils::String::toLower(shortName);
		shortName = Utils::String::replace(shortName, " ", "");
		shortName = Utils::String::replace(shortName, "'", "");
		shortName = Utils::String::replace(shortName, ",", "");
		shortName = Utils::String::replace(shortName, "-", "");
		shortName = Utils::String::replace(shortName, "game", "");

		std::string longName = genre->parent == nullptr ? genre->getLocalizedName() : genre->parent->getLocalizedName() + " / " + genre->getLocalizedName();

		CollectionSystemDecl decl;
		decl.type = (CollectionSystemType)(10000 + genre->id);
		decl.name = "_" + shortName;
		decl.longName = longName;
		decl.defaultSortId = FileSorts::FILENAME_ASCENDING;
		decl.themeFolder = "auto-" + shortName;
		decl.isCustom = false;
		decl.displayIfEmpty = false;
		ret.push_back(decl);
	}

	// Arcade systems
	for (const auto& arcade : PlatformIds::ArcadeSystems)
	{
		CollectionSystemDecl decl;
		decl.type = (CollectionSystemType)(1000 + arcade.first);
		decl.name = "z" + arcade.second.first;
		decl.longName = arcade.second.second;
		decl.defaultSortId = FileSorts::FILENAME_ASCENDING;
		decl.themeFolder = arcade.second.first;
		decl.isCustom = false;
		decl.displayIfEmpty = false;
		ret.push_back(decl);
	}

	return ret;
}
