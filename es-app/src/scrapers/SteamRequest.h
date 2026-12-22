#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_REQUEST_H
#define ES_APP_SCRAPERS_STEAM_REQUEST_H

#include "scrapers/Scraper.h"
#include "scrapers/SteamGridDBArtwork.h"
#include "scrapers/SteamStoreData.h"

#include <cstdint>
#include <string>
#include <vector>

// Asks the Steam store for one or several games, then SteamGridDB for the pictures to complete.
class SteamRequest : public ScraperHttpRequest
{
  public:
	// a game whose app id is known
	SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, uint32_t appId, HttpReqOptions* options);

	// a game searched by name: the search answer gives the ids, then one more request describes them
	SteamRequest(std::vector<ScraperSearchResult>& resultsWrite, const std::string& title, bool isManualScrape, HttpReqOptions* options);

	void update() override;

  protected:
	void preProcess(const std::string& response) override;
	bool process(const std::string& response, std::vector<ScraperSearchResult>& results) override;

  private:
	void askSteamGridDB();
	void addResults();

	std::vector<uint32_t> mAppIds;
	std::string mTitle;
	bool mIsManualScrape;
	std::vector<SteamStore::Game> mGames;
	SteamGridDBArtwork mArtwork;
};

#endif   // ES_APP_SCRAPERS_STEAM_REQUEST_H
