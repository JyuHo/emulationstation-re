// One game and its achievements: the request, and the addresses of the pictures.
#include "RetroAchievements.h"
#include "RetroAchievementsData.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "Log.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "scrapers/ScraperKeys.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <string>

using Utils::RustText::append;
using Utils::RustText::view;

std::string GameInfoAndUserProgress::getImageUrl(const std::string& image) const
{
	std::string url;
	es_ra_image_url(view(image), view(ImageIcon), &url, append);
	return url;
}

std::string Achievement::getBadgeUrl()
{
	std::string url;
	es_ra_badge_url(view(BadgeName), es_ra_is_unlocked(view(DateEarned), view(DateEarnedHardcore)), &url, append);
	return url;
}

// The API returns the achievements as an object keyed by id: every field is copied, the earned ones
// are sorted first (hardcore before softcore), and a failed request keeps its error message in the
// title so that the caller can show it instead of an empty game.
GameInfoAndUserProgress RetroAchievements::getGameInfoAndUserProgress(int gameId, const std::string& userName)
{
	const std::string settingName = userName.empty() ? SystemConf::getInstance()->get("global.retroachievements.username") : std::string();
	const std::string usrName = Utils::RustText::text(es_ra_username(view(userName), view(settingName)));

	GameInfoAndUserProgress ret;
	ret.ID = 0;

	if (ScraperKeys::cheevosLogin().empty())
		return ret;

	auto options = getHttpOptions();
	HttpReq httpreq(getApiUrl("API_GetGameInfoAndUserProgress", "u=" + HttpReq::urlEncode(usrName) + "&g=" + std::to_string(gameId)), &options);
	if (httpreq.wait())
		RetroAchievementsData::parseGame(httpreq.getContent(), ret);
	else
		ret.Title = httpreq.getErrorMsg();

	return ret;
}
