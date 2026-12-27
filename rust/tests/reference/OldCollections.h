#pragma once
#ifndef ES_TESTS_OLD_COLLECTIONS_H
#define ES_TESTS_OLD_COLLECTIONS_H

// The C++ code that es-utils/src/collections.rs replaced, from CollectionSystemAuto.cpp, CollectionSystemConfig.cpp,
// CollectionSystemCustom.cpp, CollectionSystemDecls.cpp, CollectionSystemMetadata.cpp and CollectionSystemNames.cpp.
// The games and the genres are those of OldFilters.h

#include "reference/OldFilters.h"

#include "utils/StringUtil.h"

#include <algorithm>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

namespace OldCollections
{
	using OldFilters::OldGame;

	enum CollectionSystemType
	{
		AUTO_ALL_GAMES,
		AUTO_LAST_PLAYED,
		AUTO_FAVORITES,
		AUTO_AT2PLAYERS,
		AUTO_AT4PLAYERS,
		AUTO_NEVER_PLAYED,
		AUTO_ARCADE,
		AUTO_RETROACHIEVEMENTS,
		AUTO_VERTICALARCADE,
		AUTO_LIGHTGUN,
		AUTO_WHEEL,
		AUTO_TRACKBALL,
		AUTO_SPINNER,
		CUSTOM_COLLECTION,
	};

	inline bool genreExists(const OldGame* game, int wanted)
	{
		for (const auto& id : Utils::String::split(game->getMetadata(MetaDataId::GenreIds), ',', true))
		{
			auto g = OldFilters::genres.find(Utils::String::toInteger(id));
			if (g == OldFilters::genres.cend())
				continue;
			if (g->first == wanted || (g->second.parentId != 0 && OldFilters::genres.count(g->second.parentId) && g->second.parentId == wanted))
				return true;
		}
		return false;
	}

	// CollectionSystemManager::populateAutoCollection
	inline bool includes(int type, const std::string& themeFolder, const OldGame* game, bool isArcade)
	{
		bool include = true;
		switch (type)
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
			include = game->getMetadata(MetaDataId::Favorite) == "true";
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

				int val = (type == AUTO_AT2PLAYERS ? 2 : 4);
				include = range.first <= 0 ? (val == range.second) : (range.first <= val && val <= range.second);
			}
		}
		break;

		default:
			if (type >= 10000 && type < 20000)
				include = genreExists(game, type - 10000);
			else if (type >= 1000 && type < 10000)
				include = isArcade && game->getMetadata(MetaDataId::ArcadeSystemName) == themeFolder;
			break;
		}
		return include;
	}

	inline std::string genreName(const std::string& name)
	{
		std::string shortName = Utils::String::toLower(name);
		shortName = Utils::String::replace(shortName, " ", "");
		shortName = Utils::String::replace(shortName, "'", "");
		shortName = Utils::String::replace(shortName, ",", "");
		shortName = Utils::String::replace(shortName, "-", "");
		shortName = Utils::String::replace(shortName, "game", "");
		return shortName;
	}

	inline std::string getValidNewCollectionName(const std::string& inName, const std::vector<std::string>& used, int index = 0)
	{
		std::string name = inName;

		if (index == 0)
		{
			size_t remove = std::string::npos;

			// get valid name
			while ((remove = name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-[]() ")) != std::string::npos)
			{
				name.erase(remove, 1);
			}
		}
		else
		{
			name += " (" + std::to_string(index) + ")";
		}

		if (name == "")
		{
			name = "New Collection";
		}

		if (std::find(used.cbegin(), used.cend(), name) != used.cend())
		{
			if (index > 0)
			{
				name = name.substr(0, name.size() - 4);
			}
			return getValidNewCollectionName(name, used, index + 1);
		}
		return name;
	}

	// CollectionSystemManager::getCollectionsFromConfigFolder
	inline std::string nameOfFile(std::string filename)
	{
		if (filename != "custom-.cfg" && Utils::String::startsWith(filename, "custom-") && Utils::String::endsWith(filename, ".cfg"))
			return filename.substr(7, filename.size() - 11);
		if (std::filesystem::path(filename).extension() == ".xcc")
			return std::filesystem::path(filename).stem();
		return "";
	}

	// CollectionSystemManager::populateCustomCollection
	inline std::vector<std::string> games(const std::string& content)
	{
		std::vector<std::string> keys;
		std::istringstream input(content);
		for (std::string gameKey; getline(input, gameKey);)
		{
			if (gameKey.empty() || gameKey[0] == '0' || gameKey[0] == '#')
				continue;

			keys.push_back(Utils::String::trim(gameKey));
		}
		return keys;
	}

	// CollectionSystemManager::updateCollectionFolderMetadata
	inline std::vector<std::string> summary(const std::vector<OldGame>& games)
	{
		std::string rating = "0";
		std::string players = "1";
		std::string releasedate = "N/A";
		std::string developer = "None";
		std::string genre = "None";

		int games_counter = 0;
		for (auto iter = games.cbegin(); iter != games.cend(); ++iter)
		{
			games_counter++;
			if (games_counter == 5)
				break;

			std::string new_rating = iter->getMetadata(MetaDataId::Rating);
			std::string new_releasedate = iter->getMetadata(MetaDataId::ReleaseDate);
			std::string new_developer = iter->getMetadata(MetaDataId::Developer);
			std::string new_genre = iter->getMetadata(MetaDataId::Genre);
			std::string new_players = iter->getMetadata(MetaDataId::Players);

			rating = (new_rating > rating ? (new_rating != "" ? new_rating : rating) : rating);
			players = (new_players > players ? (new_players != "" ? new_players : players) : players);
			releasedate = (new_releasedate < releasedate ? (new_releasedate != "" ? new_releasedate : releasedate) : releasedate);
			developer = (developer == "None" ? new_developer : (new_developer != developer ? "Various" : new_developer));
			genre = (genre == "None" ? new_genre : (new_genre != genre ? "Various" : new_genre));
		}
		return { rating, players, releasedate, developer, genre };
	}
}   // namespace OldCollections

#endif   // ES_TESTS_OLD_COLLECTIONS_H
