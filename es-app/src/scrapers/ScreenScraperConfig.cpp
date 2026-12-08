#include "utils/Uri.h"
#include "scrapers/ScreenScraper.h"
#include "scrapers/ScreenScraperPlatformMap.h"
#include "scrapers/ScraperKeys.h"

#include "utils/TimeUtil.h"
#include "utils/StringUtil.h"
#include "FileData.h"
#include "Log.h"
#include "PlatformId.h"
#include "Settings.h"
#include "SystemData.h"
#include <pugixml/src/pugixml.hpp>
#include "SystemConf.h"
#include "LangParser.h"
#include "ApiSystem.h"
#include "Genres.h"

#include <algorithm>
#include <cstring>
#include <thread>

// bezel-16-9
// bezel-4-3

using namespace PlatformIds;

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

std::string ScreenScraperRequest::ensureUrl(const std::string& url)
{
	std::string ret = Utils::String::replace(
	    Utils::String::replace(url, " ", "%20"),
	    "#screenscraperserveur#", "https://www.screenscraper.fr/");

	if (Settings::getInstance()->getBool("FastScrap"))
	{
		Utils::Uri uri(url);

		auto gameid = uri.arguments["jeuid"];
		auto systemeid = uri.arguments["systemeid"];
		auto media = uri.arguments["media"];

		if (!gameid.empty() && !systemeid.empty() && !media.empty())
		{
			auto region = Utils::String::extractString(media, "(", ")", true);
			media = Utils::String::replace(media, region, "");
			region = Utils::String::extractString(region, "(", ")", false);

			if (media == "video" || media == "video-normalized")
				ret = "https://www.screenscraper.fr/medias/" + systemeid + "/" + gameid + "/" + media + ".mp4";
			else if (media != "manuel" && media != "map")
				ret = "https://www.screenscraper.fr/image.php?gameid=" + gameid + "&media=" + media + "&hd=0&region=" + region + "&num=&version=&maxwidth=1920&maxheight=1080";
		}
	}

	return ret;
}

ScreenScraperUser ScreenScraperRequest::processUserInfo(const pugi::xml_document& xmldoc)
{
	LOG(LogDebug) << "ScreenScraperRequest::processUserInfo >>";

	ScreenScraperUser user;

	pugi::xml_node data = xmldoc.child("Data");
	if (!data.child("ssuser"))
		return user;

	data = data.child("ssuser");

	if (data.child("id"))
		user.id = data.child("id").text().get();

	if (data.child("maxthreads"))
		user.maxthreads = data.child("maxthreads").text().as_int();

	if (data.child("requeststoday"))
		user.requestsToday = data.child("requeststoday").text().as_int();

	if (data.child("requestskotoday"))
		user.requestsKoToday = data.child("requestskotoday").text().as_int();

	if (data.child("maxrequestspermin"))
		user.maxRequestsPerMin = data.child("maxrequestspermin").text().as_int();

	if (data.child("maxrequestsperday"))
		user.maxRequestsPerDay = data.child("maxrequestsperday").text().as_int();

	if (data.child("maxrequestskoperday"))
		user.maxRequestsKoPerDay = data.child("maxrequestskoperday").text().as_int();

	return user;
}

#endif
