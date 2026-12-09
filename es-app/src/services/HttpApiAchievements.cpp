#include "HttpApi.h"

#include "RetroAchievements.h"
#include "utils/StringUtil.h"

#include <algorithm>

namespace
{
	// Hardcore mode only counts hardcore unlocks
	bool isEarned(const Achievement& achievement, bool hardcore)
	{
		return !achievement.DateEarnedHardcore.empty() || (!hardcore && !achievement.DateEarned.empty());
	}

	void writeAchievement(rapidjson::PrettyWriter<rapidjson::StringBuffer>& writer, const Achievement& achievement, bool earned)
	{
		const std::string image = "https://media.retroachievements.org/Badge/" + achievement.BadgeName + (earned ? ".png" : "_lock.png");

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
		writer.Bool(earned);
		writer.EndObject();
	}
}   // namespace

// { "hardcore": bool, "won": n, "total": n, "achievements": [ { id, title, description, points, image, earned } ] },
// unlocked first, or {} when the running game has no achievements to show
std::string HttpApi::getRunningGameAchievements()
{
	rapidjson::StringBuffer s;
	rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(s);
	writer.StartObject();

	GameInfoAndUserProgress progress;
	bool hardcore = false;
	if (RetroAchievements::getRunningGameProgress(progress, hardcore))
	{
		std::stable_partition(progress.Achievements.begin(), progress.Achievements.end(),
		    [hardcore](const Achievement& a)
		    { return isEarned(a, hardcore); });

		writer.Key("hardcore");
		writer.Bool(hardcore);
		writer.Key("won");
		writer.Int(hardcore ? progress.NumAwardedToUserHardcore : progress.NumAwardedToUser);
		writer.Key("total");
		writer.Int(progress.NumAchievements);

		writer.Key("achievements");
		writer.StartArray();
		for (const auto& achievement : progress.Achievements)
			writeAchievement(writer, achievement, isEarned(achievement, hardcore));
		writer.EndArray();
	}

	writer.EndObject();
	return s.GetString();
}
