// Copies the summary that Rust reads into the structure that the overview screen displays.
#include "RetroAchievementsInfoRust.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::text;

void setRetroAchievementsInfo(void* out, const EsRaOverview* shown) noexcept
{
	auto& info = *static_cast<RetroAchievementInfo*>(out);
	info.username = text(shown->username);
	info.points = text(shown->points);
	info.totalpoints = text(shown->totalPoints);
	info.softpoints = text(shown->softPoints);
	info.rank = text(shown->rank);
	info.userpic = text(shown->userPic);
	info.registered = text(shown->registered);
	info.error = text(shown->error);

	info.games.reserve(shown->gameCount);
	for (size_t i = 0; i < shown->gameCount; ++i)
	{
		const EsRaGame& game = shown->games[i];
		RetroAchievementGame rg = {};
		rg.id = text(game.id);
		rg.name = text(game.name);
		rg.consoleName = text(game.consoleName);
		rg.achievements = text(game.achievements);
		rg.lastplayed = text(game.lastPlayed);
		rg.badge = text(game.badge);
		rg.scoreSoftcore = game.scoreSoftcore;
		rg.scoreHardcore = game.scoreHardcore;
		rg.possibleScore = game.possibleScore;
		rg.wonAchievementsSoftcore = game.wonAchievementsSoftcore;
		rg.wonAchievementsHardcore = game.wonAchievementsHardcore;
		rg.totalAchievements = game.totalAchievements;
		info.games.push_back(rg);
	}
}
