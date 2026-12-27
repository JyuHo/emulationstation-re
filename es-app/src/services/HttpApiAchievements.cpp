#include "HttpApi.h"

#include "RetroAchievements.h"
#include "utils/JsonDocument.h"
#include "utils/StringUtil.h"

#include <algorithm>

namespace
{
	// Hardcore mode only counts hardcore unlocks
	bool isEarned(const Achievement& achievement, bool hardcore)
	{
		return !achievement.DateEarnedHardcore.empty() || (!hardcore && !achievement.DateEarned.empty());
	}

	void writeAchievement(const Utils::Json::Value& json, const Achievement& achievement, bool earned)
	{
		const std::string image = "https://media.retroachievements.org/Badge/" + achievement.BadgeName + (earned ? ".png" : "_lock.png");

		json.getOrAdd("id").setText(achievement.ID);
		json.getOrAdd("title").setText(Utils::String::trim(achievement.Title));
		json.getOrAdd("description").setText(Utils::String::trim(achievement.Description));
		json.getOrAdd("points").setInteger(Utils::String::toInteger(achievement.Points));
		json.getOrAdd("image").setText(image);
		json.getOrAdd("earned").setBoolean(earned);
	}
}   // namespace

// { "hardcore": bool, "won": n, "total": n, "achievements": [ { id, title, description, points, image, earned } ] },
// unlocked first, or {} when the running game has no achievements to show
std::string HttpApi::getRunningGameAchievements()
{
	Utils::Json::Document doc;
	const Utils::Json::Value json = doc.root();

	GameInfoAndUserProgress progress;
	bool hardcore = false;
	if (RetroAchievements::getRunningGameProgress(progress, hardcore))
	{
		std::stable_partition(progress.Achievements.begin(), progress.Achievements.end(),
		    [hardcore](const Achievement& a)
		    { return isEarned(a, hardcore); });

		json.getOrAdd("hardcore").setBoolean(hardcore);
		json.getOrAdd("won").setInteger(hardcore ? progress.NumAwardedToUserHardcore : progress.NumAwardedToUser);
		json.getOrAdd("total").setInteger(progress.NumAchievements);

		const Utils::Json::Value achievements = json.getOrAdd("achievements");
		achievements.setArray();
		for (const auto& achievement : progress.Achievements)
			writeAchievement(achievements.append(), achievement, isEarned(achievement, hardcore));
	}

	return doc.toString(4);
}
