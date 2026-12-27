#pragma once

// The C++ code that es-utils/src/games_db.rs replaced, with plain structures in place of the ones of EmulationStation.
// What rapidjson does not allow throws std::logic_error: it could stop the program.

#include "scrapers/GamesDBData.h"

#include <unordered_map>

namespace OldGamesDB
{
	struct Names
	{
		std::unordered_map<int, std::string> developers;
		std::unordered_map<int, std::string> publishers;
		std::unordered_map<int, std::string> genres;
	};

	int loadResource(std::unordered_map<int, std::string>& resource, const std::string& resource_name, const std::string& json);
	std::vector<int> ids(const std::string& response);

	// Reads the pictures of each game in "images". "wrong" is set when a game was left out
	std::vector<std::pair<GamesDB::Game, GamesDB::Medias>> process(const std::string& response, const std::string& images, const Names& names, bool& wrong);
}   // namespace OldGamesDB
