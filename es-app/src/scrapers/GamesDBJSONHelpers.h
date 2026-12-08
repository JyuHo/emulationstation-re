#pragma once

#include "ApiKeys.h"
#include "scrapers/Scraper.h"

#ifdef GAMESDB_APIKEY

#include <rapidjson/document.h>

#include <map>
#include <string>
#include <vector>

class TheGamesDBJSONRequest;

// Parsing helpers shared by the GamesDB request and game processor.
namespace GamesDBJSON
{
	std::string getStringOrThrow(const rapidjson::Value& value, const std::string& key);
	int getIntOrThrow(const rapidjson::Value& value, const std::string& key);
	int getIntOrThrow(const rapidjson::Value& value);

	std::string getBoxartImage(const rapidjson::Value& value);
	std::string getDeveloperString(const rapidjson::Value& value);
	std::string getPublisherString(const rapidjson::Value& value);
	std::string getGenreString(const rapidjson::Value& value);

	std::vector<std::string> getMediaTagNames(const std::string& imageSource);
	std::string findMedia(const std::map<std::string, std::string>& medias, const std::string& scrapeSource);

	void processGame(const rapidjson::Value& game, const rapidjson::Value& boxart,
	    std::vector<ScraperSearchResult>& results, const TheGamesDBJSONRequest& request);
}   // namespace GamesDBJSON

#endif
