#pragma once
#ifndef ES_APP_SCRAPERS_ARCADE_DB_DATA_H
#define ES_APP_SCRAPERS_ARCADE_DB_DATA_H

// Reading side of the scraper of ArcadeDB. No network and no ES types, so the unit tests can run it.
// The work is done in Rust: rust/es-utils/src/arcade_db.rs.

#include <array>
#include <string>
#include <vector>

namespace ArcadeDB
{
	// Rust knows them by their numbers: es_rust.h
	enum class Answer
	{
		Right,
		Unreadable,
		WrongRelease,
		NoGames
	};

	enum class Media
	{
		Screenshot,
		TitleShot,
		Flyer,
		Marquee,
		Video
	};

	struct Game
	{
		std::string name;
		std::string description;
		std::string year;
		std::string manufacturer;
		std::string genre;
		std::string players;
		std::array<std::string, 5> medias;   // addresses, see Media
	};

	// "error" is only for an answer that cannot be read
	Answer checkGames(const std::string& json, std::string& error);

	// The games that have a name
	std::vector<Game> parseGames(const std::string& json, bool prefersShortNames);

	// Media of the game for a scrape source ("ss", "box-2D"...), or "".
	std::string findMedia(const Game& game, const std::string& scrapeSource);
}   // namespace ArcadeDB

#endif   // ES_APP_SCRAPERS_ARCADE_DB_DATA_H
