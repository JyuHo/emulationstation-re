#pragma once

// The C++ code that used rapidjson to read the answers of RetroAchievements. What rapidjson does not allow throws
// std::logic_error: it could stop the program.

#include "RetroAchievementsData.h"

namespace OldRetroAchievementsData
{
	bool parseGame(const std::string& json, GameInfoAndUserProgress& ret);
	bool parseSummary(const std::string& json, UserSummary& ret);
	bool parseRank(const std::string& json, UserRankAndScore& ret);
	bool parseLogin(const std::string& json, std::string& tokenOrError);
	std::map<std::string, std::string> parseHashes(const std::string& official, const std::string& library);
}   // namespace OldRetroAchievementsData
