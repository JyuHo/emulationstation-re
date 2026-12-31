// RetroAchievements API helpers: the URL carries the API key of the user, the user agent names the
// build. The other files of the API use them.
#include "ApiKeys.h"
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "EmulationStation.h"
#include "HttpReq.h"
#include "scrapers/ScraperKeys.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>

// Use empty UserAgent with doRequest.php calls
HttpReqOptions getHttpOptions()
{
	HttpReqOptions options;

	const std::string login = ScraperKeys::cheevosLogin();
	std::string agent;
	if (es_ra_user_agent(Utils::RustText::view(login), Utils::RustText::view(PROGRAM_VERSION_STRING), &agent, Utils::RustText::append))
		options.userAgent = agent;

	return options;
}

std::string RetroAchievements::getApiUrl(const std::string& method, const std::string& parameters)
{
	std::string url;
	es_ra_api_url(Utils::RustText::view(method), Utils::RustText::view(ScraperKeys::cheevosLogin()), Utils::RustText::view(parameters), &url,
	    Utils::RustText::append);
	return url;
}
