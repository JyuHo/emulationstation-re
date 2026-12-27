// The addresses of the requests to ScreenScraper, with the keys of ES and the account of the player
#include "HttpReq.h"
#include "Settings.h"
#include "scrapers/ScraperKeys.h"
#include "scrapers/ScreenScraper.h"

#if defined(SCREENSCRAPER_DEV_LOGIN)

std::string ScreenScraperRequest::ScreenScraperConfig::getGameSearchUrl(const std::string& gameName, bool jeuRecherche) const
{
	const std::string devLogin = ScraperKeys::screenScraperDevLogin();

	std::string ret = API_URL_BASE + "/jeuInfos.php?" + devLogin +
	    +"&softname=" + HttpReq::urlEncode(VERSIONED_SOFT_NAME) + "&output=xml" + "&romnom=" + HttpReq::urlEncode(gameName);

	if (jeuRecherche)
	{
		ret = std::string(API_URL_BASE) + "/jeuRecherche.php?" + devLogin +
		    +"&softname=" + HttpReq::urlEncode(VERSIONED_SOFT_NAME) + "&output=xml" + "&recherche=" + HttpReq::urlEncode(gameName);
	}

	std::string user = Settings::getInstance()->getString("ScreenScraperUser");
	std::string pass = Settings::getInstance()->getString("ScreenScraperPass");

	if (!user.empty() && !pass.empty())
		ret = ret + "&ssid=" + HttpReq::urlEncode(user) + "&sspassword=" + HttpReq::urlEncode(pass);

	return ret;
}

std::string ScreenScraperRequest::ScreenScraperConfig::getUserInfoUrl() const
{
	std::string ret = API_URL_BASE + "/ssuserInfos.php?" + ScraperKeys::screenScraperDevLogin() +
	    +"&softname=" + HttpReq::urlEncode(VERSIONED_SOFT_NAME) + "&output=xml";

	std::string user = Settings::getInstance()->getString("ScreenScraperUser");
	std::string pass = Settings::getInstance()->getString("ScreenScraperPass");

	if (!user.empty() && !pass.empty())
		ret = ret + "&ssid=" + HttpReq::urlEncode(user) + "&sspassword=" + HttpReq::urlEncode(pass);

	return ret;
}

#endif
