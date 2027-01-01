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

// The best rating, the oldest date... of the first games
static void setSummary(FolderData* folder, const std::vector<FileData*>& games)
{
	std::vector<const EsMetadata*> fields;
	fields.reserve(games.size());
	for (const FileData* game : games)
		fields.push_back(game->getMetadata().fields());

	const std::string none = _("None");
	// TRANSLATION: number of developpers / various developpers
	const std::string various = _("Various");
	es_collection_summary({ fields.data(), fields.size() }, Utils::RustText::view(none), Utils::RustText::view(various), folder, [](void* out, const EsCollectionSummary* summary)
	    {
		auto* folder = static_cast<FolderData*>(out);
		folder->setMetadata(MetaDataId::Rating, Utils::RustText::text(summary->rating));
		folder->setMetadata(MetaDataId::Players, Utils::RustText::text(summary->players));
		folder->setMetadata(MetaDataId::ReleaseDate, Utils::RustText::text(summary->releaseDate));
		folder->setMetadata(MetaDataId::Developer, Utils::RustText::text(summary->developer));
		folder->setMetadata(MetaDataId::Genre, Utils::RustText::text(summary->genre)); });
}

void CollectionSystemManager::updateCollectionFolderMetadata(SystemData* sys)
{
	FolderData* rootFolder = sys->getRootFolder();

	std::string desc = _("This collection is empty.");
	std::string video;
	std::string thumbnail;
	std::string image;
	std::string marquee;

	const auto& games = rootFolder->getChildren();
	setSummary(rootFolder, games);

	if (games.size() > 0)
	{
		const size_t shown = std::min<size_t>(games.size(), es_collection_summary_count());
		std::vector<std::string> gameNames;
		gameNames.reserve(shown);
		for (size_t i = 0; i < shown; i++)
			gameNames.push_back(games[i]->getName());
		std::vector<EsText> nameViews;
		nameViews.reserve(gameNames.size());
		for (const std::string& gameName : gameNames)
			nameViews.push_back(Utils::RustText::view(gameName));
		std::string games_list;
		es_collection_games_list({ nameViews.data(), nameViews.size() }, &games_list, Utils::RustText::append);

		const int games_counter = static_cast<int>(games.size());
		const char* translated = ngettext("This collection contains %i game: %s", "This collection contains %i games, including: %s", games_counter);
		std::string formatted;
		es_collection_description(Utils::RustText::view(translated != nullptr ? translated : ""), games_counter, Utils::RustText::view(games_list), &formatted, Utils::RustText::append);

		desc = formatted;

		FileData* randomGame = sys->getRandomGame();
		if (randomGame != nullptr)
		{
			video = randomGame->getVideoPath();
			thumbnail = randomGame->getThumbnailPath();
			image = randomGame->getImagePath();
			marquee = randomGame->getMarqueePath();
		}
	}

	rootFolder->setMetadata(MetaDataId::Desc, desc);
	rootFolder->setMetadata(MetaDataId::Video, video);
	rootFolder->setMetadata(MetaDataId::Thumbnail, thumbnail);
	rootFolder->setMetadata(MetaDataId::Image, image);
	rootFolder->setMetadata(MetaDataId::Marquee, marquee);
	rootFolder->setMetadata(MetaDataId::Wheel, marquee);
	rootFolder->setMetadata(MetaDataId::KidGame, "false");
	rootFolder->setMetadata(MetaDataId::Hidden, "false");
	rootFolder->setMetadata(MetaDataId::Favorite, "false");

	auto theme = sys->getTheme();
	if (theme)
	{
		const ThemeData::ThemeElement* logoElem = theme->getElement("system", "logo", "image");
		if (logoElem && logoElem->has("path"))
		{
			std::string path = logoElem->get<std::string>("path");
			rootFolder->setMetadata(MetaDataId::Marquee, path);
			rootFolder->setMetadata(MetaDataId::Wheel, path);
		}
	}

	rootFolder->getMetadata().resetChangedFlag();
}
