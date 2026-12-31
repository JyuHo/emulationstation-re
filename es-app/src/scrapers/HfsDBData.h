#pragma once
#ifndef ES_APP_SCRAPERS_HFSDB_DATA_H
#define ES_APP_SCRAPERS_HFSDB_DATA_H

// Reading side of the scraper of HfsDB. No network and no ES types, so the unit tests can run it.
// The work is done in Rust: rust/es-utils/src/hfs_db.rs.

#include <array>
#include <string>
#include <vector>

namespace HfsDB
{
	// Rust knows them by their numbers: es_rust.h
	enum class Answer
	{
		Right,
		Unreadable,
		NoGames,
		WrongGames
	};

	enum class Media
	{
		Screenshot,
		TitleShot,
		Box2d,
		Box3d,
		Logo,
		Marquee,
		Video,
		Manual,
		FanArt,
		BoxBack
	};

	struct Game
	{
		int system = -1;   // negative when it is not known
		std::string name;
		std::string description;
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
		std::array<std::string, 4> releaseDates;   // the best first, YYYY-MM-DDTHH:MM:SS
		std::array<std::string, 10> medias;        // addresses, see Media
	};

	// Key for the next requests, empty when the answer has none
	std::string parseToken(const std::string& json);

	// "error" is only for an answer that cannot be read
	Answer checkGames(const std::string& json, std::string& error);

	// One game for each result, even if it has nothing. The language has two letters
	std::vector<Game> parseGames(const std::string& json, const std::string& language, bool stopAfterFirst = false);

	// First media of the game that matches the scrape source ("ss", "box-2D"...), or "".
	std::string findMedia(const Game& game, const std::string& scrapeSource);
}   // namespace HfsDB

#endif   // ES_APP_SCRAPERS_HFSDB_DATA_H
