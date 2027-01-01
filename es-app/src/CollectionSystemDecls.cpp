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

namespace
{
	void setDeclaration(void* out, const EsCollectionDeclaration* decl) noexcept
	{
		auto& target = *static_cast<CollectionSystemDecl*>(out);
		target.type = static_cast<CollectionSystemType>(decl->type);
		target.name = Utils::RustText::text(decl->name);
		target.themeFolder = Utils::RustText::text(decl->themeFolder);
	}
}   // namespace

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
		es_collection_genre_declaration(genre->id, Utils::RustText::view(shortName), &decl, setDeclaration);
		decl.longName = genre->getLocalizedName();
		decl.defaultSortId = FileSorts::FILENAME_ASCENDING;
		decl.isCustom = false;
		decl.displayIfEmpty = false;
		ret.push_back(decl);
	}

	// Arcade systems
	for (const auto& arcade : PlatformIds::getArcadeSystems())
	{
		CollectionSystemDecl decl;
		es_collection_arcade_declaration(arcade.number, Utils::RustText::view(arcade.shortName), &decl, setDeclaration);
		decl.longName = arcade.name;
		decl.defaultSortId = FileSorts::FILENAME_ASCENDING;
		decl.isCustom = false;
		decl.displayIfEmpty = false;
		ret.push_back(decl);
	}

	return ret;
}
