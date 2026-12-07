#pragma once
#ifndef ES_APP_COMPONENTS_SCRAPER_SEARCH_ASYNC_H
#define ES_APP_COMPONENTS_SCRAPER_SEARCH_ASYNC_H

#include "scrapers/Scraper.h"

#include <memory>
#include <string>
#include <thread>

class ScraperSearch;

// Runs Scraper::search() in a thread, so that building the requests (hashing the ROM, asking for a
// token) cannot freeze the UI. The component polls update() and takes the handle once it is ready.
class ScraperAsyncRequestsBuilder : public ScraperSearchHandle
{
  public:
	ScraperAsyncRequestsBuilder(Scraper* scraper, ScraperSearch* search);

	void loadSearchHandleAsync();
	void update() override;

	ScraperSearchHandle* ExtractSearchHandle();

  private:
	Scraper* mScraper;
	ScraperSearch* mSearch;
	std::thread* mThread;

	std::string mError;
	bool mFinished;

	std::unique_ptr<ScraperSearchHandle> mSearchHandle;
};

#endif   // ES_APP_COMPONENTS_SCRAPER_SEARCH_ASYNC_H
