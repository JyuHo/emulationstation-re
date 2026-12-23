#include <stdexcept>
#define RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : throw std::logic_error(#x))

#include "reference/Achievements.h"

#include "utils/StringUtil.h"

#include <rapidjson/document.h>

#include <algorithm>

namespace
{
	// The hashes only have digits and letters without accents
	std::string upper(std::string text)
	{
		std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c)
		    { return static_cast<char>(std::toupper(c)); });
		return text;
	}

int jsonInt(const rapidjson::Value& val, const std::string& name)
{
	if (!val.HasMember(name.c_str()))
		return 0;

	const rapidjson::Value& value = val[name.c_str()];
	
	if (value.IsInt())
		return value.GetInt();
	
	if (value.IsString())
		return Utils::String::toInteger(value.GetString());

	return 0;
}

std::string jsonString(const rapidjson::Value& val, const std::string& name)
{
	if (!val.HasMember(name.c_str()))
		return "";

	const rapidjson::Value& value = val[name.c_str()];

	if (value.IsInt())
		return std::to_string(value.GetInt());

	if (value.IsString())
		return value.GetString();

	return "";
}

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

bool OldRetroAchievementsData::parseGame(const std::string& json, GameInfoAndUserProgress& ret)
{
	rapidjson::Document doc;
	doc.Parse(json.c_str());
	if (doc.HasParseError())
		return false;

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

	if (doc.HasMember("Achievements"))
	{
		const rapidjson::Value& ra = doc["Achievements"];
		for (auto achivId = ra.MemberBegin(); achivId != ra.MemberEnd(); ++achivId)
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
	}

	std::sort(ret.Achievements.begin(), ret.Achievements.end(), sortAchievements);
	return true;
}

bool OldRetroAchievementsData::parseSummary(const std::string& json, UserSummary& ret)
{
	rapidjson::Document doc;
	doc.Parse(json.c_str());
	if (doc.HasParseError())
		return false;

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

	if (doc.HasMember("RecentlyPlayed"))
	{
		for (auto& recent : doc["RecentlyPlayed"].GetArray())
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
	}

	if (doc.HasMember("Awarded"))
	{
		const rapidjson::Value& ra = doc["Awarded"];
		for (auto achivId = ra.MemberBegin(); achivId != ra.MemberEnd(); ++achivId)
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
	}

	if (doc.HasMember("RecentAchievements"))
	{
		const rapidjson::Value& ra = doc["RecentAchievements"];
		for (auto achivId = ra.MemberBegin(); achivId != ra.MemberEnd(); ++achivId)
		{
			std::string gameID = achivId->name.GetString();

			for (auto itrc = achivId->value.MemberBegin(); itrc != achivId->value.MemberEnd(); ++itrc)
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
	return true;
}

bool OldRetroAchievementsData::parseRank(const std::string& json, UserRankAndScore& ret)
{
	rapidjson::Document doc;
	doc.Parse(json.c_str());
	if (doc.HasParseError())
		return false;

	ret.Score = jsonInt(doc, "Score");
	ret.SoftcoreScore = jsonInt(doc, "SoftcoreScore");
	ret.Rank = jsonString(doc, "Rank");
	ret.TotalRanked = jsonInt(doc, "TotalRanked");
	return true;
}

bool OldRetroAchievementsData::parseLogin(const std::string& json, std::string& tokenOrError)
{
	rapidjson::Document ogdoc;
	ogdoc.Parse(json.c_str());
	if (ogdoc.HasParseError() || !ogdoc.HasMember("Success"))
	{
		tokenOrError = "Unable to parse response";
		return false;
	}

	if (ogdoc["Success"].IsTrue())
	{
		if (ogdoc.HasMember("Token"))
			tokenOrError = ogdoc["Token"].GetString();

		return true;
	}

	if (ogdoc.HasMember("Error"))
		tokenOrError = ogdoc["Error"].GetString();
	return false;
}

std::map<std::string, std::string> OldRetroAchievementsData::parseHashes(const std::string& official, const std::string& library)
{
	std::map<std::string, std::string> ret;
	std::map<int, std::string> officialGames;
	{
		rapidjson::Document ogdoc;
		ogdoc.Parse(official.c_str());
		if (ogdoc.HasParseError())
			return ret;

		if (!ogdoc.HasMember("Response"))
			return ret;

		const rapidjson::Value& response = ogdoc["Response"];
		for (auto it = response.MemberBegin(); it != response.MemberEnd(); ++it)
		{
			int gameId = Utils::String::toInteger(it->name.GetString());

			if (it->value.GetType() == rapidjson::Type::kStringType)
				officialGames[gameId] = it->value.GetString();
			else if (it->value.GetType() == rapidjson::Type::kNumberType)
				officialGames[gameId] = std::to_string(it->value.GetInt());
		}
	}
	{
		rapidjson::Document doc;
		doc.Parse(library.c_str());
		if (doc.HasParseError())
			return ret;

		if (!doc.HasMember("MD5List"))
			return ret;

		const rapidjson::Value& mdlist = doc["MD5List"];
		for (auto it = mdlist.MemberBegin(); it != mdlist.MemberEnd(); ++it)
		{
			std::string name = upper(it->name.GetString());

			if (!it->value.IsInt())
				continue;

			int gameId = it->value.GetInt();

			if (officialGames.find(gameId) == officialGames.cend())
				continue;

			ret[name] = std::to_string(gameId);
		}
	}
	return ret;
}
