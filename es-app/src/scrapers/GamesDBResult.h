#pragma once

#include "scrapers/GamesDBData.h"
#include "scrapers/Scraper.h"

namespace GamesDB
{
	// What the player sees of a game, with the pictures chosen in the settings
	ScraperSearchResult toResult(const Game& game, const Medias& medias);
}   // namespace GamesDB
