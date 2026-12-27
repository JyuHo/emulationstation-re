// Conversion of the API summary into the structure the screens display: the rank and points, the
// user picture, and one entry per recently played game with the score of its awards.
#include "RetroAchievements.h"
#include "RetroAchievementsInternal.h"

#include "utils/StringUtil.h"

#include <string>

RetroAchievementInfo RetroAchievements::toRetroAchivementInfo(UserSummary& ret)
{
	RetroAchievementInfo info;

	if (ret.Username.empty() && !ret.Status.empty())
	{
		info.error = ret.Status;
		return info;
	}

	info.userpic = "https://retroachievements.org" + ret.UserPic;
	info.rank = ret.Rank;

	if (!ret.TotalRanked.empty() && !ret.Rank.empty())
		info.rank = ret.Rank + " / " + ret.TotalRanked;

	info.points = ret.TotalPoints;
	info.totalpoints = ret.TotalTruePoints;

	if (!ret.TotalSoftcorePoints.empty())
		info.softpoints = std::to_string(Utils::String::toInteger(ret.TotalSoftcorePoints));
	else
		info.softpoints = std::to_string(Utils::String::toInteger(info.totalpoints) - Utils::String::toInteger(info.points));

	info.username = ret.Username;
	info.registered = ret.MemberSince;

	for (const auto& played : ret.RecentlyPlayed)
	{
		RetroAchievementGame rg = {};
		rg.id = played.GameID;

		if (!played.ImageIcon.empty())
			rg.badge = "http://i.retroachievements.org" + played.ImageIcon;

		rg.name = played.Title;   // +" [" + played.ConsoleName + "]";
		rg.consoleName = played.ConsoleName;
		rg.lastplayed = played.LastPlayed;

		auto aw = ret.Awarded.find(played.GameID);
		if (aw != ret.Awarded.cend())
		{
			if (aw->second.NumAchieved == 0 && aw->second.ScoreAchieved == 0)
				continue;

			rg.wonAchievementsSoftcore = aw->second.NumAchieved;
			rg.wonAchievementsHardcore = aw->second.NumAchievedHardcore;
			rg.totalAchievements = aw->second.NumPossibleAchievements;

			rg.achievements = std::to_string(aw->second.NumAchieved) + " of " + std::to_string(aw->second.NumPossibleAchievements);

			rg.scoreSoftcore = aw->second.ScoreAchieved;
			rg.scoreHardcore = aw->second.ScoreAchievedHardcore;
			rg.possibleScore = aw->second.PossibleScore;
		}

		info.games.push_back(rg);
	}

	return info;
}
