#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_SCRAPER_COMMON_H
#define ES_APP_SCRAPERS_STEAM_SCRAPER_COMMON_H

// What the Steam and the SteamGridDB scrapers share: which game to ask for, and how the pictures of
// a store page fill the media the settings ask for.

#include "scrapers/Scraper.h"

#include <cstdint>
#include <string>

namespace SteamScraperCommon
{
	struct Query
	{
		uint32_t appId = 0;   // 0 when the launcher does not name one
		std::string title;    // empty when only the app id is known
	};

	struct Artwork
	{
		std::string screenshot;
		std::string box;
		std::string logo;
		std::string fanart;
	};

	bool isSupportedPlatform(SystemData* system);

	Query query(const ScraperSearchParams& params);

	void addArtwork(ScraperSearchResult& result, const Artwork& artwork);
}   // namespace SteamScraperCommon

#endif   // ES_APP_SCRAPERS_STEAM_SCRAPER_COMMON_H
