// User calls of the RetroAchievements API: the summary used by the overview screen, with the
// recently played games, the awards and the recent achievements, and the rank and score pair.
#include "RetroAchievements.h"
#include "RetroAchievementsData.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "utils/StringUtil.h"

#include <string>

// The summary is one request for the points, the recently played games, the awards and the recent
// achievements. Each section is optional: a private profile or an older server simply omits it, and
// the screen then shows whatever came back instead of failing the whole call.
UserSummary RetroAchievements::getUserSummary(const std::string& userName, int gameCount)
{
	auto usrName = userName;
	if (usrName.empty())
		usrName = SystemConf::getInstance()->get("global.retroachievements.username");

	UserSummary ret;

	std::string count = std::to_string(gameCount);

	auto options = getHttpOptions();
	HttpReq httpreq(getApiUrl("API_GetUserSummary", "u=" + HttpReq::urlEncode(usrName) + "&g=" + count + "&a=" + count), &options);
	if (httpreq.wait())
	{
		if (RetroAchievementsData::parseSummary(httpreq.getContent(), ret))
			ret.Username = usrName;
		else
			ret.Status = _("INVALID CONTENT");
	}
	else
		ret.Status = httpreq.getErrorMsg();

	return ret;
}

UserRankAndScore RetroAchievements::getUserRankAndScore(const std::string& userName)
{
	auto usrName = userName;
	if (usrName.empty())
		usrName = SystemConf::getInstance()->get("global.retroachievements.username");

	UserRankAndScore ret;

	auto options = getHttpOptions();

	HttpReq request(getApiUrl("API_GetUserRankAndScore", "u=" + HttpReq::urlEncode(usrName)), &options);
	if (request.wait())
	{
		if (!RetroAchievementsData::parseRank(request.getContent(), ret))
			throw std::domain_error("Error while parsing API GetUserRankAndScore response");
	}
	else
		throw std::domain_error("Error while accessing API GetUserRankAndScore :\n" + request.getErrorMsg());

	return ret;
}
