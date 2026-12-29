#pragma once

// A game of RetroAchievements and what a player did in it. Field names follow the upstream API so
// that RetroAchievementsData can map them directly. Many numbers stay texts, as the API gives them.

#include <string>
#include <vector>

// One achievement. DateEarned and DateEarnedHardcore are empty until the player has it.
struct Achievement
{
	std::string ID;
	std::string NumAwarded;
	std::string NumAwardedHardcore;
	std::string Title;
	std::string Description;
	std::string Points;
	std::string TrueRatio;
	std::string Author;
	std::string DateModified;
	std::string DateCreated;
	std::string BadgeName;
	int DisplayOrder;
	std::string MemAddr;
	std::string DateEarned;
	std::string DateEarnedHardcore;

	std::string getBadgeUrl();
};

// Answer of API_GetGameInfoAndUserProgress: the achievements come with the ones the player has first.
// When the request fails, ID is 0 or Title says why.
struct GameInfoAndUserProgress
{
	int ID;
	std::string Title;
	int ConsoleID;
	int ForumTopicID;
	int Flags;
	std::string ImageIcon;
	std::string ImageTitle;
	std::string ImageIngame;
	std::string ImageBoxArt;
	std::string Publisher;
	std::string Developer;
	std::string Genre;
	std::string Released;
	bool IsFinal;
	std::string ConsoleName;
	std::string RichPresencePatch;
	int NumAchievements;
	std::string NumDistinctPlayersCasual;
	std::string NumDistinctPlayersHardcore;
	std::vector<Achievement> Achievements;
	int NumAwardedToUser;
	int NumAwardedToUserHardcore;
	std::string UserCompletion;
	std::string UserCompletionHardcore;

	std::string getImageUrl(const std::string& image = "") const;
};
