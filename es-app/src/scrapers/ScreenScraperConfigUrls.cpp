// The search addresses of ScreenScraper for a file and for the name that the player typed
#include "HttpReq.h"
#include "Settings.h"
#include "scrapers/ScraperKeys.h"
#include "scrapers/ScreenScraper.h"
#include "es_rust.h"
#include "utils/RustText.h"

#if defined(SCREENSCRAPER_DEV_LOGIN)

using Utils::RustText::append;
using Utils::RustText::view;

std::string ScreenScraperRequest::ScreenScraperConfig::getGameFileSearchUrl(const std::string& displayName, const std::string& fileName, bool isDirectory) const
{
	const std::string devLogin = ScraperKeys::screenScraperDevLogin();
	const std::string softName = VERSIONED_SOFT_NAME;
	const std::string user = Settings::getInstance()->getString("ScreenScraperUser");
	const std::string pass = Settings::getInstance()->getString("ScreenScraperPass");

	std::string ret;
	es_screen_scraper_file_url(view(devLogin), view(softName), view(displayName), view(fileName), isDirectory, view(user), view(pass), &ret, append);
	return ret;
}

std::string ScreenScraperRequest::ScreenScraperConfig::getGameNameSearchUrl(const std::string& nameOverride) const
{
	const std::string devLogin = ScraperKeys::screenScraperDevLogin();
	const std::string softName = VERSIONED_SOFT_NAME;
	const std::string user = Settings::getInstance()->getString("ScreenScraperUser");
	const std::string pass = Settings::getInstance()->getString("ScreenScraperPass");

	std::string ret;
	es_screen_scraper_override_search_url(view(devLogin), view(softName), view(nameOverride), view(user), view(pass), &ret, append);
	return ret;
}

#endif
