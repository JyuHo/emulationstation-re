// RetroAchievements API helpers: the URL carries the API key of the user, the user agent names the
// build. The other files of the API use them.
#include "ApiKeys.h"
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "EmulationStation.h"
#include "HttpReq.h"
#include "scrapers/ScraperKeys.h"
#include "utils/StringUtil.h"

#include <string>

// Use empty UserAgent with doRequest.php calls
HttpReqOptions getHttpOptions()
{
	HttpReqOptions options;

	const std::string login = ScraperKeys::cheevosLogin();
	if (!login.empty())
	{
		std::string ret = Utils::String::extractString(login, "z=", "&");
		ret = ret + "/" + std::string(PROGRAM_VERSION_STRING);
		options.userAgent = ret;
	}

	return options;
}

std::string RetroAchievements::getApiUrl(const std::string& method, const std::string& parameters)
{
	const std::string login = ScraperKeys::cheevosLogin();
	if (!login.empty())
		return "https://retroachievements.org/API/" + method + ".php?" + login + "&" + parameters;

	return "https://retroachievements.org/API/" + method + ".php?" + parameters;
}
