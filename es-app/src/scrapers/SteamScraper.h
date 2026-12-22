#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_SCRAPER_H
#define ES_APP_SCRAPERS_STEAM_SCRAPER_H

#include "scrapers/Scraper.h"

#include <cstdint>
#include <string>
#include <vector>

// Metadata and artwork of the Steam store, for PC games. No account and no key.
class SteamScraper : public Scraper
{
  public:
	void generateRequests(const ScraperSearchParams& params,
	    std::queue<std::unique_ptr<ScraperRequest>>& requests,
	    std::vector<ScraperSearchResult>& results) override;

	bool isSupportedPlatform(SystemData* system) override;

	const std::set<ScraperMediaSource>& getSupportedMedias() override;
};

class SteamRequest : public ScraperHttpRequest
{
  public:
	// a game whose app id is known
	SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, uint32_t appId, HttpReqOptions* options);

	// a game searched by name: the search answer gives the ids, then one more request describes them
	SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& title, bool isManualScrape, HttpReqOptions* options);

  protected:
	void preProcess(const std::string& response) override;
	bool process(const std::string& response, std::vector<ScraperSearchResult>& results) override;

  private:
	std::vector<uint32_t> mAppIds;
	std::string mTitle;
	bool mIsManualScrape;
};

#endif   // ES_APP_SCRAPERS_STEAM_SCRAPER_H
