#include "utils/Uri.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScreenScraperPlatformMap.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include <pugixml/src/pugixml.hpp>
#include "SystemConf.h"
#include "LangParser.h"
#include "ApiSystem.h"
#include "Genres.h"

#include <algorithm>
#include <cstring>
#include <thread>

// bezel-16-9
// bezel-4-3

using namespace PlatformIds;

#if defined(SCREENSCRAPER_DEV_LOGIN)

void ScreenScraperRequest::processGenres(pugi::xml_node game, const std::string& language, ScraperSearchResult& result)
{
	if (game.child("genres"))
	{
		bool adultGame = false;

		std::set<std::string> genreIds;

		std::string genre;
		std::string subgenre;

		for (pugi::xml_node node : game.child("genres").children("genre"))
		{
			if (strcmp(node.attribute("langue").value(), "en") == 0)
			{
				std::string name = node.text().get();
				auto typeGenre = Genres::fromGenreName(name);
				if (typeGenre != nullptr)
				{
					adultGame |= (typeGenre->id == GENRE_ADULT);

					if (typeGenre->parentId != 0)
						genreIds.erase(std::to_string(typeGenre->parentId));

					bool childexists = std::find_if(typeGenre->children.cbegin(), typeGenre->children.cend(),
					                       [genreIds](GameGenre* ch)
					                       { return genreIds.find(std::to_string(ch->id)) != genreIds.cend(); }) != typeGenre->children.cend();

					if (!childexists)
						genreIds.insert(std::to_string(typeGenre->id));
				}
			}

			if (strcmp(node.attribute("principale").value(), "1") == 0 && strcmp(node.attribute("langue").value(), language.c_str()) == 0)
				genre = node.text().get();

			if (strcmp(node.attribute("principale").value(), "0") == 0 && strcmp(node.attribute("langue").value(), language.c_str()) == 0)
				subgenre = node.text().get();
		}

		if (language != "en")
		{
			for (pugi::xml_node node : game.child("genres").children("genre"))
			{
				if (genre.empty() && strcmp(node.attribute("principale").value(), "1") == 0 && strcmp(node.attribute("langue").value(), "en") == 0)
					genre = node.text().get();

				if (subgenre.empty() && strcmp(node.attribute("principale").value(), "0") == 0 && strcmp(node.attribute("langue").value(), "en") == 0)
					subgenre = node.text().get();
			}
		}

		auto sep = genre.find('/');
		if (sep != std::string::npos)
			genre = Utils::String::trim(genre.substr(0, sep));

		sep = subgenre.find('/');
		if (genre.empty() || sep != std::string::npos)
			genre = subgenre;
		else if (!genre.empty() && !subgenre.empty())
			genre = genre + " / " + subgenre;

		if (!genre.empty())
			result.mdl.set(MetaDataId::Genre, genre);

		if (genreIds.size() > 0)
		{
			std::vector<std::string> list;
			list.reserve(genreIds.size());
			for (const auto& id : genreIds)
				list.push_back(id);

			result.mdl.set(MetaDataId::GenreIds, Utils::String::join(list, ","));
		}
		else
			Genres::convertGenreToGenreIds(&result.mdl);

		if (adultGame)
			result.mdl.set(MetaDataId::KidGame, "false");
	}
}

#endif
