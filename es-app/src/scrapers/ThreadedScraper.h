#pragma once
#ifndef ES_APP_SCRAPERS_THREADED_SCRAPER_H
#define ES_APP_SCRAPERS_THREADED_SCRAPER_H

#include "scrapers/Scraper.h"

#include <queue>

class Window;

// The scrape of a whole list of games in the background, in Rust: rust/es-utils/src/scraper_list.rs
namespace ThreadedScraper
{
	// Does nothing if a list goes on
	void start(Window* window, const std::queue<ScraperSearchParams>& searches);
	bool isRunning();
	void stop();
	void stopAndWait();   // before the games and the window are freed
}   // namespace ThreadedScraper

#endif   // ES_APP_SCRAPERS_THREADED_SCRAPER_H
