// Hash library of RetroAchievements: the official game list gives the ids of the games that have
// achievements, and the MD5 list maps a hash to one of those ids. Both are fetched on demand and
// filtered to the official games only.
#include "RetroAchievements.h"
#include "RetroAchievementsData.h"
#include "RetroAchievementsInternal.h"

#include "HttpReq.h"

#include <map>
#include <stdexcept>
#include <string>

std::map<std::string, std::string> RetroAchievements::getCheevosHashes()
{
	auto options = getHttpOptions();

	HttpReq library("https://retroachievements.org/dorequest.php?r=hashlibrary", &options);
	HttpReq official("https://retroachievements.org/dorequest.php?r=officialgameslist", &options);

	if (!official.wait())
		throw std::domain_error("Error while accessing retroachievements official games list :\n" + official.getErrorMsg());

	if (!library.wait())
		throw std::domain_error("Error while accessing retroachievements hashlibrary :\n" + library.getErrorMsg());

	return RetroAchievementsData::parseHashes(official.getContent(), library.getContent());
}
