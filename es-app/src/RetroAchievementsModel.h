#pragma once

// RetroAchievements API model: the JSON payloads of the user endpoints. Field names follow the upstream
// API so that RetroAchievementsData can map them directly.
//
// UserSummary describes a player and carries the recent games and achievements shown in the
// overlay; RetroAchievementsGameModel.h has the details of one game. The small
// structures below mirror the nested objects of those responses (awards, recent games, ranks).

#include "RetroAchievementsGameModel.h"

#include <map>
#include <string>
#include <vector>

// What the player won in one game, and what there is to win.
struct Award
{
	int NumPossibleAchievements;
	int PossibleScore;
	int NumAchieved;
	int NumAchievedHardcore;

	int ScoreAchieved;
	int ScoreAchievedHardcore;
};

// One of the games that the player started lately.
struct RecentGame
{
	std::string GameID;
	std::string ConsoleID;
	std::string ConsoleName;
	std::string Title;
	std::string ImageIcon;
	std::string LastPlayed;
	std::string MyVote;
};

// One of the achievements that the player won lately.
struct RecentAchievement
{
	std::string ID;
	std::string GameID;
	std::string GameTitle;
	std::string Title;
	std::string Description;
	std::string Points;
	std::string BadgeName;
	std::string IsAwarded;
	std::string DateAwarded;
	std::string HardcoreAchieved;
};

// Answer of API_GetUserSummary. Awarded and RecentAchievements have the ids of the games as keys. When
// the request fails, Status says why.
struct UserSummary
{
	std::string Username;

	std::string getBadge()
	{
		return "https://retroachievements.org" + UserPic;
	}

	int RecentlyPlayedCount;
	std::vector<RecentGame> RecentlyPlayed;
	std::string MemberSince;
	std::string RichPresenceMsg;
	std::string LastGameID;
	std::string ContribCount;
	std::string ContribYield;
	std::string TotalPoints;
	std::string TotalTruePoints;
	std::string TotalSoftcorePoints;
	std::string Permissions;
	std::string Untracked;
	std::string ID;
	std::string UserWallActive;
	std::string Motto;
	std::string Rank;
	std::string TotalRanked;
	std::map<std::string, Award> Awarded;
	std::map<std::string, std::vector<RecentAchievement>> RecentAchievements;
	std::string Points;
	std::string UserPic;
	std::string Status;
};

// Answer of API_GetUserRankAndScore.
struct UserRankAndScore
{
	int Score;
	int SoftcoreScore;
	std::string Rank;
	int TotalRanked;
};

// One line of the overview screen, made by toRetroAchivementInfo.
struct RetroAchievementGame
{
	std::string id;
	std::string name;
	std::string consoleName;
	std::string achievements;
	std::string lastplayed;
	std::string badge;

	int scoreSoftcore;
	int scoreHardcore;
	int possibleScore;

	int wonAchievementsSoftcore;
	int wonAchievementsHardcore;
	int totalAchievements;
};

// The overview screen: the texts are ready to be shown.
struct RetroAchievementInfo
{
	std::string username;
	std::string points;
	std::string totalpoints;
	std::string softpoints;
	std::string rank;
	std::string userpic;
	std::string registered;
	std::string error;
	std::vector<RetroAchievementGame> games;
};
