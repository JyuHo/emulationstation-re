#include "HttpApi.h"

#include "RetroAchievements.h"
#include "es_rust.h"
#include "utils/RustText.h"

#include <vector>

using Utils::RustText::view;

// { "hardcore": bool, "won": n, "total": n, "achievements": [ { id, title, description, points, image, earned } ] },
// unlocked first, or {} when the running game has no achievements to show
std::string HttpApi::getRunningGameAchievements()
{
	GameInfoAndUserProgress progress;
	bool hardcore = false;
	const bool hasProgress = RetroAchievements::getRunningGameProgress(progress, hardcore);

	std::vector<EsRaRunningAchievement> achievements;
	achievements.reserve(progress.Achievements.size());
	for (const Achievement& achievement : progress.Achievements)
		achievements.push_back({ view(achievement.ID), view(achievement.Title), view(achievement.Description), view(achievement.Points),
		    view(achievement.BadgeName), view(achievement.DateEarned), view(achievement.DateEarnedHardcore) });

	std::string json;
	es_ra_running_json(hasProgress, hardcore, progress.NumAwardedToUser, progress.NumAwardedToUserHardcore, progress.NumAchievements,
	    achievements.data(), achievements.size(), &json, Utils::RustText::append);
	return json;
}
