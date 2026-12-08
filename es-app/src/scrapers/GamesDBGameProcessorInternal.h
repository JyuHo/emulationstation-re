#pragma once

#include "scrapers/GamesDBJSONHelpers.h"

#ifdef GAMESDB_APIKEY

namespace GamesDBJSON
{
	using GamesDBMedias = std::map<std::string, std::string>;

	void applyGameMetadata(const rapidjson::Value& game, ScraperSearchResult& result);
	void collectGameImages(const rapidjson::Value& boxart, const std::string& id, const std::string& baseImageUrlThumb,
	    const TheGamesDBJSONRequest& request, GamesDBMedias& medias);
	void applyGameMediaUrls(ScraperSearchResult& result, const GamesDBMedias& medias);
}   // namespace GamesDBJSON

#endif
