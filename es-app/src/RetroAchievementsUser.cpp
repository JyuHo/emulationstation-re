// User calls of the RetroAchievements API: the summary used by the overview screen, with the
// recently played games, the awards and the recent achievements, and the rank and score pair.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "SystemConf.h"
#include "utils/JsonMember.h"
#include "utils/StringUtil.h"

#include <rapidjson/document.h>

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
		rapidjson::Document doc;
		doc.Parse(httpreq.getContent().c_str());
		if (doc.HasParseError())
		{
			ret.Status = _("INVALID CONTENT");
			return ret;
		}

		ret.Username = usrName;
		ret.RecentlyPlayedCount = jsonInt(doc, "RecentlyPlayedCount");
		ret.MemberSince = jsonString(doc, "MemberSince");
		ret.RichPresenceMsg = jsonString(doc, "RichPresenceMsg");
		ret.LastGameID = jsonString(doc, "LastGameID");
		ret.ContribCount = jsonString(doc, "ContribCount");
		ret.ContribYield = jsonString(doc, "ContribYield");
		ret.TotalTruePoints = jsonString(doc, "TotalTruePoints");           //
		ret.TotalSoftcorePoints = jsonString(doc, "TotalSoftcorePoints");   //
		ret.TotalPoints = jsonString(doc, "TotalPoints");
		ret.Permissions = jsonString(doc, "Permissions");
		ret.Untracked = jsonString(doc, "Untracked");
		ret.ID = jsonString(doc, "ID");
		ret.UserWallActive = jsonString(doc, "UserWallActive");
		ret.Motto = jsonString(doc, "Motto");
		ret.Rank = jsonString(doc, "Rank");
		ret.TotalRanked = jsonString(doc, "TotalRanked");
		ret.Points = jsonString(doc, "Points");
		ret.UserPic = jsonString(doc, "UserPic");
		ret.Status = jsonString(doc, "Status");

		for (auto& recent : Utils::Json::array(Utils::Json::member(doc, "RecentlyPlayed")).GetArray())
		{
			RecentGame item;
			item.GameID = jsonString(recent, "GameID");
			item.ConsoleID = jsonString(recent, "ConsoleID");
			item.ConsoleName = jsonString(recent, "ConsoleName");
			item.Title = jsonString(recent, "Title");
			item.ImageIcon = jsonString(recent, "ImageIcon");
			item.LastPlayed = jsonString(recent, "LastPlayed");
			item.MyVote = jsonString(recent, "MyVote");

			ret.RecentlyPlayed.push_back(item);
		}

		const rapidjson::Value& awarded = Utils::Json::object(Utils::Json::member(doc, "Awarded"));
		for (auto achivId = awarded.MemberBegin(); achivId != awarded.MemberEnd(); ++achivId)
		{
			std::string gameID = achivId->name.GetString();
			auto& recent = achivId->value;

			Award item;
			item.NumPossibleAchievements = jsonInt(recent, "NumPossibleAchievements");
			item.PossibleScore = jsonInt(recent, "PossibleScore");
			item.NumAchieved = jsonInt(recent, "NumAchieved");
			item.ScoreAchieved = jsonInt(recent, "ScoreAchieved");
			item.NumAchievedHardcore = jsonInt(recent, "NumAchievedHardcore");
			item.ScoreAchievedHardcore = jsonInt(recent, "ScoreAchievedHardcore");

			ret.Awarded[gameID] = item;
		}

		const rapidjson::Value& games = Utils::Json::object(Utils::Json::member(doc, "RecentAchievements"));
		for (auto achivId = games.MemberBegin(); achivId != games.MemberEnd(); ++achivId)
		{
			std::string gameID = achivId->name.GetString();

			const rapidjson::Value& achievements = Utils::Json::object(achivId->value);
			for (auto itrc = achievements.MemberBegin(); itrc != achievements.MemberEnd(); ++itrc)
			{
				auto& recent = itrc->value;
				RecentAchievement item;

				item.ID = jsonString(recent, "ID");
				item.GameID = jsonString(recent, "GameID");
				item.GameTitle = jsonString(recent, "GameTitle");
				item.Description = jsonString(recent, "Description");
				item.Points = jsonString(recent, "Points");
				item.BadgeName = jsonString(recent, "BadgeName");
				item.IsAwarded = jsonString(recent, "IsAwarded");
				item.DateAwarded = jsonString(recent, "DateAwarded");
				item.HardcoreAchieved = jsonString(recent, "HardcoreAchieved");
				ret.RecentAchievements[gameID].push_back(item);
			}
		}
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
		rapidjson::Document doc;
		doc.Parse(request.getContent().c_str());
		if (doc.HasParseError())
			throw std::domain_error("Error while parsing API GetUserRankAndScore response");

		ret.Score = jsonInt(doc, "Score");
		ret.SoftcoreScore = jsonInt(doc, "SoftcoreScore");
		ret.Rank = jsonString(doc, "Rank");
		ret.TotalRanked = jsonInt(doc, "TotalRanked");
	}
	else
		throw std::domain_error("Error while accessing API GetUserRankAndScore :\n" + request.getErrorMsg());

	return ret;
}
