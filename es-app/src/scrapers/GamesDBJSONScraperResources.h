#pragma once
#include "ApiKeys.h"
#ifndef ES_APP_SCRAPERS_GAMES_DB_JSON_SCRAPER_RESOURCES_H
#define ES_APP_SCRAPERS_GAMES_DB_JSON_SCRAPER_RESOURCES_H

#include "EmulationStation.h"

#ifdef GAMESDB_APIKEY

#include "HttpReq.h"
#include "scrapers/GamesDBData.h"

#include <array>
#include <memory>
#include <string>

// The names of the developers, the publishers and the genres. They are asked to the site once, then kept in the cache.
struct TheGamesDBJSONRequestResources
{
	void prepare();
	void ensureResources();
	std::string getApiKey() const;

	GamesDB::Names names;

  private:
	struct Resource
	{
		GamesDB::Kind kind;
		std::string file;
		std::string endpoint;
		std::unique_ptr<HttpReq> request;
	};

	bool loadFile(const Resource& resource);
	bool saveResource(const Resource& resource);

	std::array<Resource, 3> mResources{ {
		{ GamesDB::Kind::Developers, "gamesdb_developers.json", "/Developers", nullptr },
		{ GamesDB::Kind::Publishers, "gamesdb_publishers.json", "/Publishers", nullptr },
		{ GamesDB::Kind::Genres, "gamesdb_genres.json", "/Genres", nullptr },
	} };
};
#endif

#endif   // ES_APP_SCRAPERS_GAMES_DB_JSON_SCRAPER_RESOURCES_H
