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

void CollectionSystemManager::updateCollectionFolderMetadata(SystemData* sys)
{
	FolderData* rootFolder = sys->getRootFolder();

	std::string desc = _("This collection is empty.");
	std::string rating = "0";
	std::string players = "1";
	std::string releasedate = "N/A";
	std::string developer = _("None");
	std::string genre = _("None");
	std::string video;
	std::string thumbnail;
	std::string image;
	std::string marquee;

	auto games = rootFolder->getChildren();
	char trstring[1024];

	if (games.size() > 0)
	{
		std::string games_list = "";
		int games_counter = 0;
		for (auto iter = games.cbegin(); iter != games.cend(); ++iter)
		{
			games_counter++;
			if (games_counter == 5)
				break;

			FileData* file = *iter;

			std::string new_rating = file->getMetadata(MetaDataId::Rating);
			std::string new_releasedate = file->getMetadata(MetaDataId::ReleaseDate);
			std::string new_developer = file->getMetadata(MetaDataId::Developer);
			std::string new_genre = file->getMetadata(MetaDataId::Genre);
			std::string new_players = file->getMetadata(MetaDataId::Players);

			rating = (new_rating > rating ? (new_rating != "" ? new_rating : rating) : rating);
			players = (new_players > players ? (new_players != "" ? new_players : players) : players);
			releasedate = (new_releasedate < releasedate ? (new_releasedate != "" ? new_releasedate : releasedate) : releasedate);
			// TRANSLATION: number of developpers / various developpers
			developer = (developer == _("None") ? new_developer : (new_developer != developer ? _("Various") : new_developer));
			genre = (genre == _("None") ? new_genre : (new_genre != genre ? _("Various") : new_genre));

			switch (games_counter)
			{
			case 2:
			case 3:
			case 4:
				games_list += '\n';
				[[fallthrough]];
			case 1:
				games_list += "- " + file->getName();
				break;
			default:
				break;
			}
		}

		games_list = "\n" + games_list;
		games_counter = games.size();

		snprintf(trstring, 1024, ngettext("This collection contains %i game: %s", "This collection contains %i games, including: %s", games_counter), games_counter, games_list.c_str());

		desc = trstring;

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
	rootFolder->setMetadata(MetaDataId::Rating, rating);
	rootFolder->setMetadata(MetaDataId::Players, players);
	rootFolder->setMetadata(MetaDataId::Genre, genre);
	rootFolder->setMetadata(MetaDataId::ReleaseDate, releasedate);
	rootFolder->setMetadata(MetaDataId::Developer, developer);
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
