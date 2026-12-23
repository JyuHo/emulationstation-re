#pragma once
#ifndef ES_RUST_REFERENCE_STEAM_GRID_DB_DATA_H
#define ES_RUST_REFERENCE_STEAM_GRID_DB_DATA_H

// Reading side of the SteamGridDB scraper. No network and no ES types, so the unit tests can run it.

#include <string>
#include <vector>

namespace OldSteamGridDB
{
	enum class Kind
	{
		Box,
		Logo,
		FanArt
	};

	struct Game
	{
		std::string reference;   // "game/<id>" or "steam/<app id>", as the picture requests want it
		std::string name;
	};

	// The key as pasted, without the blanks around it. Empty when it cannot be one: it goes into a
	// request header.
	std::string cleanKey(const std::string& key);

	// Path and parameters of the request for the pictures of a game.
	std::string imagesPath(Kind kind, const std::string& reference);

	// Address of the best picture of an answer, empty when there is none ES can show. The answer comes
	// best first; for a fan art, the first one that is not wider than a full HD screen is preferred.
	std::string parseImage(const std::string& json, Kind kind);

	// Name of the game in a games/steam/<app id> answer.
	std::string parseGameName(const std::string& json);

	// Games of a search answer. The ones with the searched title come first; the others are only kept
	// when a person is going to choose.
	std::vector<Game> parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount);
}   // namespace OldSteamGridDB

#endif   // ES_RUST_REFERENCE_STEAM_GRID_DB_DATA_H
