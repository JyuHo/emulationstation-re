#pragma once

// The C++ code that es-utils/src/igdb.rs replaced, with plain structures in place of the ones of EmulationStation.
// What rapidjson does not allow throws std::logic_error: it could stop the program.

#include "scrapers/IGDBData.h"

namespace OldIGDB
{
	std::string token(const std::string& json);
	std::vector<IGDB::Game> process(const std::string& response);
}   // namespace OldIGDB
