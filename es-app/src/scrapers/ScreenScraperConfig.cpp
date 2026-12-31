// The addresses of the requests to ScreenScraper, with the keys of ES and the account of the player
#include "HttpReq.h"
#include "Settings.h"
#include "scrapers/ScraperKeys.h"
#include "scrapers/ScreenScraper.h"
#include "es_rust.h"
#include "utils/RustText.h"

#if defined(SCREENSCRAPER_DEV_LOGIN)

using Utils::RustText::append;
using Utils::RustText::view;

std::string ScreenScraperRequest::ScreenScraperConfig::getGameSearchUrl(const std::string& gameName, bool jeuRecherche) const
{
	const std::string devLogin = ScraperKeys::screenScraperDevLogin();
	const std::string softName = VERSIONED_SOFT_NAME;
	const std::string user = Settings::getInstance()->getString("ScreenScraperUser");
	const std::string pass = Settings::getInstance()->getString("ScreenScraperPass");

	std::string ret;
	es_screen_scraper_game_search_url(view(devLogin), view(softName), view(gameName), jeuRecherche, view(user), view(pass), &ret, append);
	return ret;
}

std::string ScreenScraperRequest::ScreenScraperConfig::getUserInfoUrl() const
{
	const std::string softName = VERSIONED_SOFT_NAME;
	const std::string user = Settings::getInstance()->getString("ScreenScraperUser");
	const std::string pass = Settings::getInstance()->getString("ScreenScraperPass");

	std::string ret;
	es_screen_scraper_user_info_url(view(ScraperKeys::screenScraperDevLogin()), view(softName), view(user), view(pass), &ret, append);
	return ret;
}

#endif
