#pragma once
#ifndef ES_APP_SCRAPERS_HFSDB_INTERNAL_H
#define ES_APP_SCRAPERS_HFSDB_INTERNAL_H

#include "scrapers/HfsDBScraper.h"
#include "PlatformId.h"

#include <rapidjson/document.h>

#include <map>
#include <string>
#include <vector>

// Shared by the files of the HfsDB scraper: the platform table maps ES platforms to the numeric
// ids of the API, the media lookup follows the source configured in the scraper settings, and the
// result is filled here so the request parsing stays a plain loop.
namespace HfsDBDetail
{
	const std::map<PlatformIds::PlatformId, std::string>& platformIds();

	void processGame(const rapidjson::Value& game, std::vector<ScraperSearchResult>& results, bool arcadeGame);

	// First media of the game that matches the scrape source ("ss", "box-2D"...), or "".
	std::string findMedia(const rapidjson::Value& game, const std::string& scrapeSource);

	// Image, thumbnail, logo, title shot, video, manual, fan art and box back, when the settings
	// enable them and the game has the media.
	void applyMediaUrls(const rapidjson::Value& game, ScraperSearchResult& result);
}   // namespace HfsDBDetail

#endif   // ES_APP_SCRAPERS_HFSDB_INTERNAL_H
