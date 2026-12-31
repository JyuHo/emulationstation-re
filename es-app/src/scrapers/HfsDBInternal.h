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

}   // namespace HfsDBDetail

#endif   // ES_APP_SCRAPERS_HFSDB_INTERNAL_H
