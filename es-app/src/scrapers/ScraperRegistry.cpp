#include "scrapers/Scraper.h"

#include "ApiKeys.h"

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): registry initialized once at startup
std::vector<std::pair<std::string, Scraper*>> Scraper::scrapers{
#ifdef SCREENSCRAPER_DEV_LOGIN
	{ "ScreenScraper", new Scraper(EsScraperKind::ScreenScraper) },
#endif

#ifdef GAMESDB_APIKEY
	{ "TheGamesDB", new Scraper(EsScraperKind::GamesDb) },
#endif

#ifdef HFS_DEV_LOGIN
	{ "HfsDB", new Scraper(EsScraperKind::HfsDb) },
#endif

	{ "IGDB", new Scraper(EsScraperKind::Igdb) },
	{ "ArcadeDB", new Scraper(EsScraperKind::ArcadeDb) },
	{ "Steam", new Scraper(EsScraperKind::Steam) },
	{ "SteamGridDB", new Scraper(EsScraperKind::SteamGridDb) }
};

// Registry lookups used by the scraper selection menu and the settings.
