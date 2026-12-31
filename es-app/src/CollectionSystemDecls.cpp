#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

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
		if (!es_collection_genre_decl(genre->parentId, genre->id))
			continue;

		std::string shortName;
		es_collection_genre_name(Utils::RustText::view(genre->nom_en), &shortName, Utils::RustText::append);

		CollectionSystemDecl decl;
		decl.type = (CollectionSystemType)(10000 + genre->id);
		decl.name = "_" + shortName;
		decl.longName = genre->getLocalizedName();
		decl.defaultSortId = FileSorts::FILENAME_ASCENDING;
		decl.themeFolder = "auto-" + shortName;
		decl.isCustom = false;
		decl.displayIfEmpty = false;
		ret.push_back(decl);
	}

	// Arcade systems
	for (const auto& arcade : PlatformIds::getArcadeSystems())
	{
		CollectionSystemDecl decl;
		decl.type = (CollectionSystemType)(1000 + arcade.number);
		decl.name = "z" + arcade.shortName;
		decl.longName = arcade.name;
		decl.defaultSortId = FileSorts::FILENAME_ASCENDING;
		decl.themeFolder = arcade.shortName;
		decl.isCustom = false;
		decl.displayIfEmpty = false;
		ret.push_back(decl);
	}

	return ret;
}
