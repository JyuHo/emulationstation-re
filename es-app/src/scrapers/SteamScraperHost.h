#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_SCRAPER_HOST_H
#define ES_APP_SCRAPERS_STEAM_SCRAPER_HOST_H

#include "scrapers/Scraper.h"
#include "scrapers/SteamGridDBArtwork.h"
#include "scrapers/SteamScraperCommon.h"
#include "scrapers/SteamStoreData.h"
#include "es_rust.h"

#include <string>
#include <vector>

// The C++ side of the Steam and SteamGridDB scraper requests: settings, callbacks and HTTP lookup storage.
namespace SteamScraperHost
{
	struct ArtworkSettings
	{
		std::string imageSource;
		std::string thumbSource;
		std::string logoSource;
		bool scrapeFanart = false;
		EsSteamArtworkSettings view() const;
	};

	ArtworkSettings readArtworkSettings();

	void loadGridGames(const std::string& response, const std::string& appReference, const std::string& title, bool isManual, std::vector<SteamGridDB::Game>& games);
	void requestWantedLookups(SteamGridDBArtwork& artwork, const std::vector<SteamGridDB::Game>& games);
	void requestStoreLookups(SteamGridDBArtwork& artwork, const std::vector<SteamStore::Game>& games);
	void addGridResults(const SteamGridDBArtwork& artwork, const std::vector<SteamGridDB::Game>& games, FileData* game, std::vector<ScraperSearchResult>& results);
	void addSteamResults(SteamGridDBArtwork& artwork, std::vector<SteamStore::Game>& games, std::vector<ScraperSearchResult>& results);
	ScraperSearchResult steamResult(const SteamStore::Game& game);
}   // namespace SteamScraperHost

#endif   // ES_APP_SCRAPERS_STEAM_SCRAPER_HOST_H
