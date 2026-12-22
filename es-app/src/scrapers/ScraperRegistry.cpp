#include "scrapers/Scraper.h"

#include "ApiKeys.h"
#include "ArcadeDBJSONScraper.h"
#include "GamesDBJSONScraper.h"
#include "HfsDBScraper.h"
#include "IGDBScraper.h"
#include "ScreenScraper.h"
#include "SteamGridDBScraper.h"
#include "SteamScraper.h"

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): registry initialized once at startup
std::vector<std::pair<std::string, Scraper*>> Scraper::scrapers{
#ifdef SCREENSCRAPER_DEV_LOGIN
	{ "ScreenScraper", new ScreenScraperScraper() },
#endif

#ifdef GAMESDB_APIKEY
	{ "TheGamesDB", new TheGamesDBScraper() },
#endif

#ifdef HFS_DEV_LOGIN
	{ "HfsDB", new HfsDBScraper() },
#endif

	{ "IGDB", new IGDBScraper() },
	{ "ArcadeDB", new ArcadeDBScraper() },
	{ "Steam", new SteamScraper() },
	{ "SteamGridDB", new SteamGridDBScraper() }
};

// Registry lookups used by the scraper selection menu and the settings.
