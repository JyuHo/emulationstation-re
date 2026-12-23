#pragma once

#include "ApiKeys.h"

#ifndef ES_APP_SCRAPERS_SCREEN_SCRAPER_H
#define ES_APP_SCRAPERS_SCREEN_SCRAPER_H

#include "scrapers/Scraper.h"
#include "EmulationStation.h"

#if defined(SCREENSCRAPER_DEV_LOGIN)

#define VERSIONED_SOFT_NAME std::string(SCREENSCRAPER_SOFTNAME) + " " + static_cast<std::string>(PROGRAM_VERSION_STRING)

namespace Utils
{
	namespace Xml
	{
		class Document;
		class Node;
	}   // namespace Xml
}   // namespace Utils

class ScreenScraperScraper : public Scraper
{
  public:
	void generateRequests(const ScraperSearchParams& params,
	    std::queue<std::unique_ptr<ScraperRequest>>& requests,
	    std::vector<ScraperSearchResult>& results) override;

	bool isSupportedPlatform(SystemData* system) override;
	int getThreadCount(std::string& result) override;

	const std::set<ScraperMediaSource>& getSupportedMedias() override;
};

struct ScreenScraperUser
{
	ScreenScraperUser()
	{
		maxthreads = 0;
		requestsToday = 0;
		requestsKoToday = 0;
		maxRequestsPerMin = 0;
		maxRequestsPerDay = 0;
		maxRequestsKoPerDay = 0;
	}

	std::string id;   // ScreenScraper user id
	int maxthreads;   // allowed worker count

	int requestsToday;     // daily quota
	int requestsKoToday;   // failed requests today

	int maxRequestsPerMin;     // rate limit
	int maxRequestsPerDay;     // daily limit
	int maxRequestsKoPerDay;   // failed limit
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
		std::string getUserInfoUrl() const;                                                           // quotas endpoint

		// Access to the API
		const std::string API_URL_BASE = "https://api.screenscraper.fr/api2";   // API root
		std::string region = "US";                                              // preferred media region

	} configuration;

	static ScreenScraperUser processUserInfo(const Utils::Xml::Document& xmldoc);   // parse quotas

  protected:
	bool process(const std::string& response, std::vector<ScraperSearchResult>& results) override;   // parse a page
	std::string ensureUrl(const std::string& url);                                                   // escape URL

	void processGame(const Utils::Xml::Document& xmldoc, std::vector<ScraperSearchResult>& results);
	bool isGameRequest()
	{
		return !mRequestQueue;
	}

	std::queue<std::unique_ptr<ScraperRequest>>* mRequestQueue;

  private:
	void processGenres(const Utils::Xml::Node& game, const std::string& language, ScraperSearchResult& result);
	void processFamilies(const Utils::Xml::Node& game, const std::string& language, ScraperSearchResult& result);
	void processMedia(const Utils::Xml::Node& media_list, const std::string& language, const std::string& region, ScraperSearchResult& result);
	void addMedia(ScraperSearchResult& result, const Utils::Xml::Node& media_list, MetaDataId id, const std::string& source,
	    const std::string& language, const std::string& region, const std::string& label);

	std::vector<std::string> getRipList(const std::string& imageSource);
	Utils::Xml::Node findMedia(const Utils::Xml::Node& media_list, const std::vector<std::string>& mediaNames, const std::string& language, const std::string& region);
	Utils::Xml::Node findMedia(const Utils::Xml::Node& media_list, const std::string& mediaName, const std::string& language, const std::string& region);

	std::string mFileName;
	bool mIsArcade = false;
};
#endif

#endif   // ES_APP_SCRAPERS_SCREEN_SCRAPER_H
