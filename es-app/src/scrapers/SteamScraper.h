#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_SCRAPER_H
#define ES_APP_SCRAPERS_STEAM_SCRAPER_H

#include "scrapers/Scraper.h"

// Metadata and artwork of the Steam store, for PC games. No account and no key; with a SteamGridDB key,
// that site completes the pictures.
class SteamScraper : public Scraper
{
  public:
	void generateRequests(const ScraperSearchParams& params,
	    std::queue<std::unique_ptr<ScraperRequest>>& requests,
	    std::vector<ScraperSearchResult>& results) override;

	bool isSupportedPlatform(SystemData* system) override;
	EsScraperKind getScraperKind() const override
	{
		return EsScraperKind::Steam;
	}
};

#endif   // ES_APP_SCRAPERS_STEAM_SCRAPER_H
