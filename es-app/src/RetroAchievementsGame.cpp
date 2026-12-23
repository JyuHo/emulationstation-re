// One game and its achievements: the request, and the addresses of the pictures.
#include "RetroAchievements.h"
#include "RetroAchievementsData.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "Log.h"
#include "SystemConf.h"
#include "scrapers/ScraperKeys.h"
#include "utils/StringUtil.h"

#include <string>

std::string GameInfoAndUserProgress::getImageUrl(const std::string& image)
{
	if (image.empty())
		return "http://i.retroachievements.org" + ImageIcon;

	return "http://i.retroachievements.org" + image;
}

std::string Achievement::getBadgeUrl()
{
	if (!DateEarned.empty() || !DateEarnedHardcore.empty())
		return "http://i.retroachievements.org/Badge/" + BadgeName + ".png";

	return "http://i.retroachievements.org/Badge/" + BadgeName + "_lock.png";
}

// The API returns the achievements as an object keyed by id: every field is copied, the earned ones
// are sorted first (hardcore before softcore), and a failed request keeps its error message in the
// title so that the caller can show it instead of an empty game.
GameInfoAndUserProgress RetroAchievements::getGameInfoAndUserProgress(int gameId, const std::string& userName)
{
	auto usrName = userName;
	if (usrName.empty())
		usrName = SystemConf::getInstance()->get("global.retroachievements.username");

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
