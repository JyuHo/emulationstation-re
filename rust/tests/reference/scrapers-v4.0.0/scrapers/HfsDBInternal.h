#pragma once
#ifndef ES_APP_SCRAPERS_HFSDB_INTERNAL_H
#define ES_APP_SCRAPERS_HFSDB_INTERNAL_H

#include "scrapers/HfsDBData.h"
#include "scrapers/HfsDBScraper.h"

#include <vector>

// Shared by the files of the HfsDB scraper: the result of a game is filled apart so the request stays a plain loop.
namespace HfsDBDetail
{
	void processGame(const HfsDB::Game& game, std::vector<ScraperSearchResult>& results, bool arcadeGame);

	// Image, thumbnail, logo, title shot, video, manual, fan art and box back, when the settings
	// enable them and the game has the media.
	void applyMediaUrls(const HfsDB::Game& game, ScraperSearchResult& result);
}   // namespace HfsDBDetail

#endif   // ES_APP_SCRAPERS_HFSDB_INTERNAL_H
