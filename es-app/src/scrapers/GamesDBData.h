#pragma once
#ifndef ES_APP_SCRAPERS_GAMES_DB_DATA_H
#define ES_APP_SCRAPERS_GAMES_DB_DATA_H

// Reading side of the scraper of TheGamesDB. No network and no ES types, so the unit tests can run it.
// The work is done in Rust: rust/es-utils/src/games_db.rs.

#include "es_rust.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace GamesDB
{
	// Rust knows them by their numbers: es_rust.h
	enum class Kind
	{
		Developers,
		Publishers,
		Genres
	};

	// What checkGames says about an answer
	enum class Answer
	{
		Right,
		Unreadable,
		NoGames,
		NoCovers
	};

	// A game of an answer. Its texts are empty when the site does not know them
	struct Game
	{
		int id = 0;
		std::string name;
		std::string description;
		std::string releaseDate;   // YYYY-MM-DD
		std::string developer;
		std::string publisher;
		std::string genre;
		std::string players;
		std::string boxart;   // address of a small picture
	};

	// Addresses of the pictures, by type
	using Medias = std::map<std::string, std::string>;

	// The games only have the numbers of their developers, publishers and genres
	class Names
	{
	  public:
		// Adds the names of an answer. False, and why, when there is none
		bool read(Kind kind, const std::string& json, std::string& error);
		bool isComplete() const;
		const EsGamesDbNames* get() const;

	  private:
		std::unique_ptr<EsGamesDbNames, void (*)(EsGamesDbNames*)> mNames{ es_games_db_names_new(), es_games_db_names_close };
	};

	// "error" is only for an answer that cannot be read
	Answer checkGames(const std::string& json, std::string& error);

	// Why the site refuses to answer: "API KEY REFUSED", or what it says. Empty for something else
	std::string parseRefusal(const std::string& json);

	std::vector<int> parseIds(const std::string& json);
	std::vector<Game> parseGames(const std::string& json, const Names& names);

	// Adds the pictures of a game. The types that are already there are kept
	void parseImages(const std::string& json, int id, Medias& medias);
}   // namespace GamesDB

#endif   // ES_APP_SCRAPERS_GAMES_DB_DATA_H
