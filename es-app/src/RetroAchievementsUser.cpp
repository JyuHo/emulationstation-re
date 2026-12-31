// User calls of the RetroAchievements API: the summary used by the overview screen, with the
// recently played games, the awards and the recent achievements, and the rank and score pair.
#include "RetroAchievements.h"
#include "RetroAchievementsData.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>

// The summary is one request for the points, the recently played games, the awards and the recent
// achievements. Each section is optional: a private profile or an older server simply omits it, and
// the screen then shows whatever came back instead of failing the whole call.
UserSummary RetroAchievements::getUserSummary(const std::string& userName, int gameCount)
{
	const std::string settingName = userName.empty() ? SystemConf::getInstance()->get("global.retroachievements.username") : std::string();
	const std::string usrName = Utils::RustText::text(es_ra_username(Utils::RustText::view(userName), Utils::RustText::view(settingName)));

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
