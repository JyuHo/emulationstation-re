#pragma once

// Requests to RetroAchievements. RetroAchievementsModel.h has what they give.

#include <string>
#include <vector>
#include <map>

#include "ApiSystem.h"
#include "RetroAchievementsModel.h"

class SystemData;

class RetroAchievements
{
public:
	static std::string				getApiUrl(const std::string& method, const std::string& parameters);
	static UserSummary				getUserSummary(const std::string& userName = "", int gameCount = 100);
	static GameInfoAndUserProgress	getGameInfoAndUserProgress(int gameId, const std::string& userName = "");
	// Progress of the running game, refreshed once a minute at most; false when it has no achievements to show
	static bool getRunningGameProgress(GameInfoAndUserProgress& progress, bool& hardcore);
	static UserRankAndScore         getUserRankAndScore(const std::string& userName);

	static RetroAchievementInfo		toRetroAchivementInfo(UserSummary& ret);

	static std::map<std::string, std::string>	getCheevosHashes();

	static std::string				getCheevosHash(SystemData* pSystem, const std::string& fileName);
	static bool						testAccount(const std::string& username, const std::string& password, std::string& tokenOrError);

private:
	static std::string				getCheevosHashFromFile(int consoleId, const std::string& fileName);
};
