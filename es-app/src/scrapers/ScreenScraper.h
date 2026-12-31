#pragma once

#include "ApiKeys.h"

#ifndef ES_APP_SCRAPERS_SCREEN_SCRAPER_H
#define ES_APP_SCRAPERS_SCREEN_SCRAPER_H

#include "scrapers/Scraper.h"
#include "EmulationStation.h"

#if defined(SCREENSCRAPER_DEV_LOGIN)

#define VERSIONED_SOFT_NAME std::string(SCREENSCRAPER_SOFTNAME) + " " + static_cast<std::string>(PROGRAM_VERSION_STRING)

class ScreenScraperScraper : public Scraper
{
  public:
	void generateRequests(const ScraperSearchParams& params,
	    std::queue<std::unique_ptr<ScraperRequest>>& requests,
	    std::vector<ScraperSearchResult>& results) override;

	bool isSupportedPlatform(SystemData* system) override;
	int getThreadCount(std::string& result) override;
	EsScraperKind getScraperKind() const override
	{
		return EsScraperKind::ScreenScraper;
	}
};

class ScreenScraperRequest : public ScraperHttpRequest
{
  public:
	// ctor for a GetGameList request
	ScreenScraperRequest(
	    std::queue<std::unique_ptr<ScraperRequest>>& requestsWrite,
	    std::vector<ScraperSearchResult>& resultsWrite,
	    const std::string& url,
	    const std::string& fileName,
	    bool isManualScrape,
	    bool isArcade = false)
	    : ScraperHttpRequest(resultsWrite, url, nullptr, isManualScrape), mRequestQueue(&requestsWrite)
	{
		mFileName = fileName;   // ROM file name for the query
		mIsArcade = isArcade;   // arcade names get the version suffix of arcaderoms.xml
	}

	// Settings for the scraper
	static const struct ScreenScraperConfig
	{
		ScreenScraperConfig() {};

		std::string getGameSearchUrl(const std::string& gameName, bool jeuRecherche = false) const;   // search endpoint
		std::string getGameFileSearchUrl(const std::string& displayName, const std::string& fileName, bool isDirectory) const;
		std::string getGameNameSearchUrl(const std::string& nameOverride) const;
		std::string getUserInfoUrl() const;                                                           // quotas endpoint

		// Access to the API
		const std::string API_URL_BASE = "https://api.screenscraper.fr/api2";   // API root
	} configuration;

  protected:
	bool process(const std::string& response, std::vector<ScraperSearchResult>& results) override;   // parse a page

	bool isGameRequest()
	{
		return !mRequestQueue;
	}

	std::queue<std::unique_ptr<ScraperRequest>>* mRequestQueue;

  private:
	std::string mFileName;
	bool mIsArcade = false;
};
#endif

#endif   // ES_APP_SCRAPERS_SCREEN_SCRAPER_H
