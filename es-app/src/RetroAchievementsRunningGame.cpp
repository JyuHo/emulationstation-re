#include "RetroAchievements.h"

#include "FileData.h"
#include "MetaData.h"
#include "SystemConf.h"
#include "utils/StringUtil.h"

#include <chrono>
#include <mutex>

// Achievements of the running game for the web dashboard. Adapted from batocera-emulationstation
// fbea5d9eb (its control center's achievements tab).
namespace
{
	bool isCheevosActive(FileData* game)
	{
		if (SystemConf::getInstance()->get("global.retroachievements.username").empty() || game->getCurrentGameSetting("retroachievements") != "1")
			return false;

		if (Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId)) <= 0)
			return false;

		return game->isFeatureSupported(EmulatorFeatures::cheevos);
	}
}   // namespace

// The dashboard polls every few seconds: one RetroAchievements request a minute per game at most.
// Offline, or after a failed refresh, the last list of the same game is kept.
bool RetroAchievements::getRunningGameProgress(GameInfoAndUserProgress& progress, bool& hardcore)
{
	static std::mutex lock;
	static int cachedId = 0;
	static GameInfoAndUserProgress cached;
	static std::chrono::steady_clock::time_point cachedAt;

	FileData* game = FileData::GetRunningGame();
	if (game == nullptr || !isCheevosActive(game))
		return false;

	const int id = Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId));
	hardcore = game->getCurrentGameSetting("retroachievements.hardcore") == "1";

	std::unique_lock<std::mutex> guard(lock);
	const auto now = std::chrono::steady_clock::now();
	if (id != cachedId || now - cachedAt > std::chrono::seconds(60))
	{
		GameInfoAndUserProgress info = getGameInfoAndUserProgress(id);
		if (info.ID == id || id != cachedId)
			cached = info;

		cachedId = id;
		cachedAt = now;
	}

	if (cached.ID != id || cached.Achievements.empty() || cached.NumAchievements <= 0)
		return false;

	progress = cached;
	return true;
}
