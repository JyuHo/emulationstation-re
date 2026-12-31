#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_GRID_DB_SCRAPER_H
#define ES_APP_SCRAPERS_STEAM_GRID_DB_SCRAPER_H

#include "scrapers/Scraper.h"
#include "scrapers/SteamGridDBArtwork.h"

#include <string>
#include <vector>

// Box, logo and fan art of SteamGridDB, for PC games. It needs the API key of the user and leaves
// the texts of the game as they are.
class SteamGridDBScraper : public Scraper
{
  public:
	void generateRequests(const ScraperSearchParams& params,
	    std::queue<std::unique_ptr<ScraperRequest>>& requests,
	    std::vector<ScraperSearchResult>& results) override;

	bool isSupportedPlatform(SystemData* system) override;
	EsScraperKind getScraperKind() const override
	{
		return EsScraperKind::SteamGridDb;
	}
};

// Finds the game, by its app id or by name, then its pictures.
class SteamGridDBRequest : public ScraperHttpRequest
{
  public:
	SteamGridDBRequest(std::vector<ScraperSearchResult>& resultsWrite, const ScraperSearchParams& params, uint32_t appId, HttpReqOptions* options);
	SteamGridDBRequest(std::vector<ScraperSearchResult>& resultsWrite, const ScraperSearchParams& params, const std::string& title, HttpReqOptions* options);

	void update() override;

  protected:
	bool process(const std::string& response, std::vector<ScraperSearchResult>& results) override;

  private:
	void addResults();

	ScraperSearchParams mParams;
	std::string mAppReference;
	std::string mTitle;
	std::vector<SteamGridDB::Game> mGames;
	SteamGridDBArtwork mArtwork;
};

#endif   // ES_APP_SCRAPERS_STEAM_GRID_DB_SCRAPER_H
