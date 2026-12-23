#pragma once

// The C++ code that es-utils/src/arcade_db.rs replaced, with plain structures in place of the ones of EmulationStation.
// What rapidjson does not allow throws std::logic_error: it could stop the program.

#include "scrapers/ArcadeDBData.h"

namespace OldArcadeDB
{
	struct Game
	{
		ArcadeDB::Game game;               // without its medias
		std::vector<std::string> medias;   // for each source
	};

	std::vector<Game> process(const std::string& response, bool prefersShortNames, const std::vector<std::string>& sources);
}   // namespace OldArcadeDB
