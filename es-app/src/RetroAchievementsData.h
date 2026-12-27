#pragma once
#ifndef ES_APP_RETRO_ACHIEVEMENTS_DATA_H
#define ES_APP_RETRO_ACHIEVEMENTS_DATA_H

// What the answers of RetroAchievements say, without any request, so that the unit tests can run it. A field that is
// missing or has a wrong type is empty. The functions give false for an answer that cannot be read.

#include "RetroAchievementsModel.h"

#include <map>
#include <string>

namespace RetroAchievementsData
{
	// The earned achievements come first
	bool parseGame(const std::string& json, GameInfoAndUserProgress& ret);

	bool parseSummary(const std::string& json, UserSummary& ret);
	bool parseRank(const std::string& json, UserRankAndScore& ret);

	// True when the account is right. Gives its token, else why it is refused
	bool parseLogin(const std::string& json, std::string& tokenOrError);

	// The numbers of the official games, by hash
	std::map<std::string, std::string> parseHashes(const std::string& official, const std::string& library);
}   // namespace RetroAchievementsData

#endif   // ES_APP_RETRO_ACHIEVEMENTS_DATA_H
