#include "RetroAchievementsData.h"

#include "es_rust.h"
#include "utils/JsonDocument.h"
#include "utils/JsonLoose.h"
#include "utils/RustText.h"

#include <algorithm>

using Utils::Json::looseInt;
using Utils::Json::looseText;
using Utils::Json::Value;
using Utils::RustText::view;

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

	void addHash(void* out, int32_t game, EsText hash) noexcept
	{
		(*static_cast<std::map<std::string, std::string>*>(out))[Utils::RustText::text(hash)] = std::to_string(game);
	}
}   // namespace

bool RetroAchievementsData::parseGame(const std::string& json, GameInfoAndUserProgress& ret)
{
	Utils::Json::Document document;
	if (!document.parse(json))
		return false;

	const Value doc = document.root();
	ret.ID = looseInt(doc["ID"]);
	ret.Title = looseText(doc["Title"]);
	ret.ConsoleID = looseInt(doc["ConsoleID"]);
	ret.ForumTopicID = looseInt(doc["ForumTopicID"]);
	ret.Flags = looseInt(doc["Flags"]);
	ret.ImageIcon = looseText(doc["ImageIcon"]);
	ret.ImageTitle = looseText(doc["ImageTitle"]);
	ret.ImageIngame = looseText(doc["ImageIngame"]);
	ret.ImageBoxArt = looseText(doc["ImageBoxArt"]);
	ret.Publisher = looseText(doc["Publisher"]);
	ret.Developer = looseText(doc["Developer"]);
	ret.Genre = looseText(doc["Genre"]);
	ret.Released = looseText(doc["Released"]);
	ret.ConsoleName = looseText(doc["ConsoleName"]);
	ret.NumDistinctPlayersCasual = looseText(doc["NumDistinctPlayersCasual"]);
	ret.NumDistinctPlayersHardcore = looseText(doc["NumDistinctPlayersHardcore"]);
	ret.NumAchievements = looseInt(doc["NumAchievements"]);
	ret.NumAwardedToUser = looseInt(doc["NumAwardedToUser"]);
	ret.NumAwardedToUserHardcore = looseInt(doc["NumAwardedToUserHardcore"]);
	ret.UserCompletion = looseText(doc["UserCompletion"]);
	ret.UserCompletionHardcore = looseText(doc["UserCompletionHardcore"]);

	for (const Value& recent : doc["Achievements"].children())
	{
		Achievement item;
		item.ID = looseText(recent["ID"]);
		item.NumAwarded = looseText(recent["NumAwarded"]);
		item.NumAwardedHardcore = looseText(recent["NumAwardedHardcore"]);
		item.Title = looseText(recent["Title"]);
		item.Description = looseText(recent["Description"]);
		item.Points = looseText(recent["Points"]);
		item.TrueRatio = looseText(recent["TrueRatio"]);
		item.Author = looseText(recent["Author"]);
		item.DateModified = looseText(recent["DateModified"]);
		item.DateCreated = looseText(recent["DateCreated"]);
		item.BadgeName = looseText(recent["BadgeName"]);
		item.DisplayOrder = looseInt(recent["DisplayOrder"]);
		item.DateEarned = looseText(recent["DateEarned"]);
		item.DateEarnedHardcore = looseText(recent["DateEarnedHardcore"]);

		ret.Achievements.push_back(item);
	}

	std::sort(ret.Achievements.begin(), ret.Achievements.end(), sortAchievements);
	return true;
}

bool RetroAchievementsData::parseSummary(const std::string& json, UserSummary& ret)
{
	Utils::Json::Document document;
	if (!document.parse(json))
		return false;

	const Value doc = document.root();
	ret.RecentlyPlayedCount = looseInt(doc["RecentlyPlayedCount"]);
	ret.MemberSince = looseText(doc["MemberSince"]);
	ret.RichPresenceMsg = looseText(doc["RichPresenceMsg"]);
	ret.LastGameID = looseText(doc["LastGameID"]);
	ret.ContribCount = looseText(doc["ContribCount"]);
	ret.ContribYield = looseText(doc["ContribYield"]);
	ret.TotalTruePoints = looseText(doc["TotalTruePoints"]);
	ret.TotalSoftcorePoints = looseText(doc["TotalSoftcorePoints"]);
	ret.TotalPoints = looseText(doc["TotalPoints"]);
	ret.Permissions = looseText(doc["Permissions"]);
	ret.Untracked = looseText(doc["Untracked"]);
	ret.ID = looseText(doc["ID"]);
	ret.UserWallActive = looseText(doc["UserWallActive"]);
	ret.Motto = looseText(doc["Motto"]);
	ret.Rank = looseText(doc["Rank"]);
	ret.TotalRanked = looseText(doc["TotalRanked"]);
	ret.Points = looseText(doc["Points"]);
	ret.UserPic = looseText(doc["UserPic"]);
	ret.Status = looseText(doc["Status"]);

	for (const Value& recent : doc["RecentlyPlayed"].children())
	{
		RecentGame item;
		item.GameID = looseText(recent["GameID"]);
		item.ConsoleID = looseText(recent["ConsoleID"]);
		item.ConsoleName = looseText(recent["ConsoleName"]);
		item.Title = looseText(recent["Title"]);
		item.ImageIcon = looseText(recent["ImageIcon"]);
		item.LastPlayed = looseText(recent["LastPlayed"]);
		item.MyVote = looseText(recent["MyVote"]);
		ret.RecentlyPlayed.push_back(item);
	}

	for (const Value& recent : doc["Awarded"].children())
	{
		Award item;
		item.NumPossibleAchievements = looseInt(recent["NumPossibleAchievements"]);
		item.PossibleScore = looseInt(recent["PossibleScore"]);
		item.NumAchieved = looseInt(recent["NumAchieved"]);
		item.ScoreAchieved = looseInt(recent["ScoreAchieved"]);
		item.NumAchievedHardcore = looseInt(recent["NumAchievedHardcore"]);
		item.ScoreAchievedHardcore = looseInt(recent["ScoreAchievedHardcore"]);
		ret.Awarded[recent.name()] = item;
	}

	for (const Value& game : doc["RecentAchievements"].children())
	{
		for (const Value& recent : game.children())
		{
			RecentAchievement item;
			item.ID = looseText(recent["ID"]);
			item.GameID = looseText(recent["GameID"]);
			item.GameTitle = looseText(recent["GameTitle"]);
			item.Description = looseText(recent["Description"]);
			item.Points = looseText(recent["Points"]);
			item.BadgeName = looseText(recent["BadgeName"]);
			item.IsAwarded = looseText(recent["IsAwarded"]);
			item.DateAwarded = looseText(recent["DateAwarded"]);
			item.HardcoreAchieved = looseText(recent["HardcoreAchieved"]);
			ret.RecentAchievements[game.name()].push_back(item);
		}
	}

	return true;
}

bool RetroAchievementsData::parseRank(const std::string& json, UserRankAndScore& ret)
{
	Utils::Json::Document document;
	if (!document.parse(json))
		return false;

	const Value doc = document.root();
	ret.Score = looseInt(doc["Score"]);
	ret.SoftcoreScore = looseInt(doc["SoftcoreScore"]);
	ret.Rank = looseText(doc["Rank"]);
	ret.TotalRanked = looseInt(doc["TotalRanked"]);
	return true;
}

bool RetroAchievementsData::parseLogin(const std::string& json, std::string& tokenOrError)
{
	Utils::Json::Document doc;
	if (!doc.parse(json) || !doc.root()["Success"].exists())
	{
		tokenOrError = "Unable to parse response";
		return false;
	}

	const bool isRight = doc.root()["Success"].boolean();
	tokenOrError = doc.root()[isRight ? "Token" : "Error"].text(tokenOrError);
	return isRight;
}

std::map<std::string, std::string> RetroAchievementsData::parseHashes(const std::string& official, const std::string& library)
{
	std::map<std::string, std::string> hashes;
	es_achievements_hashes(view(official), view(library), &hashes, addHash);
	return hashes;
}
