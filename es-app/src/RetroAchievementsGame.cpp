// One game and its achievements: the record, the per-achievement fields, and the sort that puts
// the earned achievements first, hardcore before softcore, then the display order of the game.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "Log.h"
#include "SystemConf.h"
#include "scrapers/ScraperKeys.h"
#include "utils/JsonMember.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <algorithm>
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

namespace
{
	// Earned achievements first, hardcore before softcore, then the display order of the game.
	bool sortAchievements(const Achievement& sys1, const Achievement& sys2)
	{
		if (sys1.DateEarned.empty() != sys2.DateEarned.empty())
			return !sys1.DateEarned.empty() && sys2.DateEarned.empty();

		if (sys1.DateEarnedHardcore.empty() != sys2.DateEarnedHardcore.empty())
			return !sys1.DateEarnedHardcore.empty() && sys2.DateEarnedHardcore.empty();

		return sys1.DisplayOrder < sys2.DisplayOrder;
	}
}   // namespace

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
	{
		rapidjson::Document doc;
		doc.Parse(httpreq.getContent().c_str());
		if (doc.HasParseError())
			return ret;

		ret.ID = jsonInt(doc, "ID");
		ret.Title = jsonString(doc, "Title");
		ret.ConsoleID = jsonInt(doc, "ConsoleID");
		ret.ForumTopicID = jsonInt(doc, "ForumTopicID");
		ret.Flags = jsonInt(doc, "Flags");
		ret.ImageIcon = jsonString(doc, "ImageIcon");
		ret.ImageTitle = jsonString(doc, "ImageTitle");
		ret.ImageIngame = jsonString(doc, "ImageIngame");
		ret.ImageBoxArt = jsonString(doc, "ImageBoxArt");
		ret.Publisher = jsonString(doc, "Publisher");
		ret.Developer = jsonString(doc, "Developer");
		ret.Genre = jsonString(doc, "Genre");
		ret.Released = jsonString(doc, "Released");
		ret.ConsoleName = jsonString(doc, "ConsoleName");
		ret.NumDistinctPlayersCasual = jsonString(doc, "NumDistinctPlayersCasual");
		ret.NumDistinctPlayersHardcore = jsonString(doc, "NumDistinctPlayersHardcore");
		ret.NumAchievements = jsonInt(doc, "NumAchievements");
		ret.NumAwardedToUser = jsonInt(doc, "NumAwardedToUser");
		ret.NumAwardedToUserHardcore = jsonInt(doc, "NumAwardedToUserHardcore");
		ret.UserCompletion = jsonString(doc, "UserCompletion");
		ret.UserCompletionHardcore = jsonString(doc, "UserCompletionHardcore");

		const rapidjson::Value& achievements = Utils::Json::object(Utils::Json::member(doc, "Achievements"));
		for (auto achivId = achievements.MemberBegin(); achivId != achievements.MemberEnd(); ++achivId)
		{
			auto& recent = achivId->value;

			Achievement item;
			item.ID = jsonString(recent, "ID");
			item.NumAwarded = jsonString(recent, "NumAwarded");
			item.NumAwardedHardcore = jsonString(recent, "NumAwardedHardcore");
			item.Title = jsonString(recent, "Title");
			item.Description = jsonString(recent, "Description");
			item.Points = jsonString(recent, "Points");
			item.TrueRatio = jsonString(recent, "TrueRatio");
			item.Author = jsonString(recent, "Author");
			item.DateModified = jsonString(recent, "DateModified");
			item.DateCreated = jsonString(recent, "DateCreated");
			item.BadgeName = jsonString(recent, "BadgeName");
			item.DisplayOrder = jsonInt(recent, "DisplayOrder");
			item.DateEarned = jsonString(recent, "DateEarned");
			item.DateEarnedHardcore = jsonString(recent, "DateEarnedHardcore");

			ret.Achievements.push_back(item);
		}

		std::sort(ret.Achievements.begin(), ret.Achievements.end(), sortAchievements);
	}
	else
		ret.Title = httpreq.getErrorMsg();

	return ret;
}
