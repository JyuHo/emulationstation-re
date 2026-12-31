#include "RetroAchievements.h"

#include "FileData.h"
#include "MetaData.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"

#include <chrono>
#include <mutex>

using Utils::RustText::view;

// Achievements of the running game for the web dashboard. Adapted from batocera-emulationstation
// fbea5d9eb (its control center's achievements tab).
namespace
{
	// The settings and the identifier are checked in Rust; the temporary strings live until the call returns.
	bool isCheevosActive(FileData* game)
	{
		return es_ra_cheevos_active(view(SystemConf::getInstance()->get("global.retroachievements.username")),
		    view(game->getCurrentGameSetting("retroachievements")), view(game->getMetadata(MetaDataId::CheevosId)),
		    game->isFeatureSupported(EmulatorFeatures::cheevos));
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
	const double elapsed = std::chrono::duration<double>(now - cachedAt).count();
	if (es_ra_running_refresh_due(id, cachedId, elapsed))
	{
		GameInfoAndUserProgress info = getGameInfoAndUserProgress(id);
		if (es_ra_running_keep_cache(info.ID, id, cachedId))
			cached = info;

		cachedId = id;
		cachedAt = now;
	}

	if (!es_ra_running_can_show(cached.ID, id, cached.Achievements.size(), cached.NumAchievements))
		return false;

	progress = cached;
	return true;
}
