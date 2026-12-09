#include "HttpApi.h"

#include "FileData.h"
#include "MetaData.h"
#include "RetroAchievements.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "utils/StringUtil.h"

#include <algorithm>
#include <chrono>
#include <mutex>

// RetroAchievements progress of the running game for the web dashboard. Adapted from
// batocera-emulationstation fbea5d9eb (its control center's achievements tab).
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

	// Hardcore mode only counts hardcore unlocks
	bool isHardcoreActive(FileData* game)
	{
		return game->getCurrentGameSetting("retroachievements.hardcore") == "1";
	}

	// The dashboard polls every few seconds: one RetroAchievements request a minute per game at most.
	// Offline, or after a failed refresh, the last list of the same game is kept.
	bool getRunningGameProgress(FileData*& game, GameInfoAndUserProgress& progress)
	{
		static std::mutex lock;
		static int cachedId = 0;
		static GameInfoAndUserProgress cached;
		static std::chrono::steady_clock::time_point cachedAt;

		game = FileData::GetRunningGame();
		if (game == nullptr || !isCheevosActive(game))
			return false;

		const int id = Utils::String::toInteger(game->getMetadata(MetaDataId::CheevosId));

		std::unique_lock<std::mutex> guard(lock);
		const auto now = std::chrono::steady_clock::now();
		if (id != cachedId || now - cachedAt > std::chrono::seconds(60))
		{
			GameInfoAndUserProgress info = RetroAchievements::getGameInfoAndUserProgress(id);
			if (info.ID == id || id != cachedId)
				cached = info;

			cachedId = id;
			cachedAt = now;
		}

		if (cached.ID != id || cached.Achievements.empty())
			return false;

		progress = cached;
		return true;
	}
}   // namespace

// { "hardcore": bool, "won": n, "total": n, "achievements": [ { id, title, description, points, image, earned } ] }
// unlocked first, or {} when the running game has no achievements to show
std::string HttpApi::getRunningGameAchievements()
{
	rapidjson::StringBuffer s;
	rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(s);
	writer.StartObject();

	FileData* game = nullptr;
	GameInfoAndUserProgress progress;
	if (getRunningGameProgress(game, progress) && progress.NumAchievements > 0)
	{
		const bool hardcore = isHardcoreActive(game);
		auto earned = [hardcore](const Achievement& a)
		{ return !a.DateEarnedHardcore.empty() || (!hardcore && !a.DateEarned.empty()); };
		std::stable_partition(progress.Achievements.begin(), progress.Achievements.end(), earned);

		writer.Key("hardcore");
		writer.Bool(hardcore);
		writer.Key("won");
		writer.Int(hardcore ? progress.NumAwardedToUserHardcore : progress.NumAwardedToUser);
		writer.Key("total");
		writer.Int(progress.NumAchievements);

		writer.Key("achievements");
		writer.StartArray();
		for (const auto& achievement : progress.Achievements)
		{
			const bool unlocked = earned(achievement);
			const std::string image = "https://media.retroachievements.org/Badge/" + achievement.BadgeName + (unlocked ? ".png" : "_lock.png");

			writer.StartObject();
			writer.Key("id");
			writer.String(achievement.ID.c_str());
			writer.Key("title");
			writer.String(Utils::String::trim(achievement.Title).c_str());
			writer.Key("description");
			writer.String(Utils::String::trim(achievement.Description).c_str());
			writer.Key("points");
			writer.Int(Utils::String::toInteger(achievement.Points));
			writer.Key("image");
			writer.String(image.c_str());
			writer.Key("earned");
			writer.Bool(unlocked);
			writer.EndObject();
		}
		writer.EndArray();
	}

	writer.EndObject();
	return s.GetString();
}
