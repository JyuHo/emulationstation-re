#pragma once
#ifndef ES_RUST_REFERENCE_STEAM_STORE_DATA_H
#define ES_RUST_REFERENCE_STEAM_STORE_DATA_H

// Reading side of the Steam scraper: which app a launcher file starts, which search result is the
// game, and what the store answers say. No network and no ES types, so the unit tests can run it.

#include <cstdint>
#include <string>
#include <vector>

namespace OldSteamStore
{
	struct Game
	{
		uint32_t appId = 0;
		std::string name;
		std::string description;
		std::string developer;
		std::string publisher;
		std::string genre;         // names of resources/genres.xml, separated by commas
		std::string releaseDate;   // YYYYMMDDT000000
		std::string players;       // only known for single-player games
		float rating = -1.0f;      // share of positive reviews, 0 to 1

		std::string screenshot;
		std::string box;
		std::string logo;
		std::string fanart;
		std::string video;   // short clip without sound: the trailers are only offered as streams
	};

	// The app a launcher starts: "1245620.steam", or a file that holds the id or steam://rungameid/<id>.
	// 0 when there is none (a shortcut to a non-Steam game has a 64-bit id, which the store does not know).
	uint32_t appIdFromLauncher(const std::string& stem, const std::string& content);

	// "fr_FR" -> "french"; English for a language Steam does not have.
	std::string languageFromLocale(const std::string& locale);

	// True when both names are the same game: case, punctuation, roman numerals and edition words
	// ("Remastered", "Game of the Year Edition") do not count, any other word does.
	bool isSameTitle(const std::string& left, const std::string& right);

	// App ids of a storesearch answer. The games with the searched title come first; the others are
	// only kept when a person is going to choose.
	std::vector<uint32_t> parseSearch(const std::string& json, const std::string& title, bool keepOthers, size_t maxCount);

	// The input_json parameter of IStoreBrowseService/GetItems.
	std::string itemsRequest(const std::vector<uint32_t>& appIds, const std::string& language);

	// The games of a GetItems answer, in the order of appIds. Unknown apps, DLC and soundtracks are left out.
	std::vector<Game> parseItems(const std::string& json, const std::vector<uint32_t>& appIds);
}   // namespace OldSteamStore

#endif   // ES_RUST_REFERENCE_STEAM_STORE_DATA_H
