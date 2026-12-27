#pragma once

// The C++ code that es-utils/src/hfs_db.rs replaced, with plain structures in place of the ones of EmulationStation.
// What rapidjson does not allow throws std::logic_error: it could stop the program.

#include "scrapers/HfsDBData.h"

namespace OldHfsDB
{
	struct Game
	{
		HfsDB::Game game;                  // without its medias
		std::vector<std::string> medias;   // for each source
	};

	std::string token(const std::string& json);
	std::vector<Game> process(const std::string& response, const std::string& language, const std::vector<std::string>& sources);
}   // namespace OldHfsDB
