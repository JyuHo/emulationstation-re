#pragma once
#ifndef ES_APP_SCRAPERS_STEAM_GRID_DB_ARTWORK_H
#define ES_APP_SCRAPERS_STEAM_GRID_DB_ARTWORK_H

#include "HttpReq.h"
#include "scrapers/SteamGridDBData.h"

#include <memory>
#include <string>
#include <vector>

// Looks for the pictures of one or several games on SteamGridDB, all at the same time.
// A picture that is not found, for any reason, is simply missing.
class SteamGridDBArtwork
{
  public:
	static const std::string API_URL;

	// True when the user has entered an API key.
	static bool isAvailable();

	// True when the scraper settings use this kind of picture.
	static bool isWanted(SteamGridDB::Kind kind);

	static HttpReqOptions requestOptions();

	// Adds a picture to look for. With a currentUrl, SteamGridDB is only asked when nothing is there.
	void add(size_t game, SteamGridDB::Kind kind, const std::string& reference, const std::string& currentUrl = "");

	bool isEmpty() const
	{
		return mLookups.empty();
	}

	// To call until it returns true: every answer is there.
	bool update();

	// Replaces url with the picture that was found, if there is one.
	void apply(size_t game, SteamGridDB::Kind kind, std::string& url) const;

  private:
	struct Lookup
	{
		size_t game;
		SteamGridDB::Kind kind;
		std::string reference;
		std::unique_ptr<HttpReq> probe;
		std::unique_ptr<HttpReq> request;
		std::string url;
		bool done = false;
	};

	static void update(Lookup& lookup);
	static void ask(Lookup& lookup);

	std::vector<Lookup> mLookups;
};

#endif   // ES_APP_SCRAPERS_STEAM_GRID_DB_ARTWORK_H
