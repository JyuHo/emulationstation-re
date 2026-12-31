#pragma once

#include "scrapers/GamesDBData.h"
#include "scrapers/Scraper.h"

namespace GamesDB
{
	// Adds the result of a game when it has a description or a media
	void addResult(const Game& game, const Medias& medias, std::vector<ScraperSearchResult>& results);
}   // namespace GamesDB
