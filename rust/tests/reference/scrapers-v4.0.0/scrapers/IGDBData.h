#pragma once
#ifndef ES_APP_SCRAPERS_IGDB_DATA_H
#define ES_APP_SCRAPERS_IGDB_DATA_H

// Reading side of the scraper of IGDB. No network and no ES types, so the unit tests can run it.
// The work is done in Rust: rust/es-utils/src/igdb.rs.

#include <string>
#include <vector>

namespace IGDB
{
	// Rust knows them by their numbers: es_rust.h
	enum class Answer
	{
		Right,
		Unreadable,
		NoGames
	};

	struct Game
	{
		std::string name;
		std::string description;
		std::string developer;
		std::string publisher;

		// Addresses
		std::string cover;
		std::string screenshot;
		std::string fanart;
	};

	// Key for the next requests, empty when the answer has none
	std::string parseToken(const std::string& json);

	// "error" is only for an answer that cannot be read
	Answer checkGames(const std::string& json, std::string& error);

	std::vector<Game> parseGames(const std::string& json);
}   // namespace IGDB

#endif   // ES_APP_SCRAPERS_IGDB_DATA_H
