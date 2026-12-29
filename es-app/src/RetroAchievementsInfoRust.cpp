// Reads the summary of a player with Rust: the rank and points, the picture, and the recently played games.
#include "RetroAchievementsInfoRust.h"

#include "es_rust.h"
#include "utils/RustText.h"

#include <vector>

using Utils::RustText::view;

RetroAchievementInfo retroAchievementsInfoFromRust(UserSummary& ret)
{
	std::vector<EsRaRecent> recent;
	recent.reserve(ret.RecentlyPlayed.size());
	for (const auto& played : ret.RecentlyPlayed)
		recent.push_back({ view(played.GameID), view(played.ConsoleName), view(played.Title), view(played.ImageIcon), view(played.LastPlayed) });

	std::vector<EsRaAward> awards;
	awards.reserve(ret.Awarded.size());
	for (const auto& [id, award] : ret.Awarded)
		awards.push_back({ view(id), award.NumPossibleAchievements, award.PossibleScore, award.NumAchieved, award.NumAchievedHardcore, award.ScoreAchieved, award.ScoreAchievedHardcore });

	const EsRaSummary summary = { view(ret.Username), view(ret.Status), view(ret.UserPic), view(ret.Rank), view(ret.TotalRanked), view(ret.TotalPoints), view(ret.TotalTruePoints), view(ret.TotalSoftcorePoints), view(ret.MemberSince), recent.data(), recent.size(), awards.data(), awards.size() };

	RetroAchievementInfo info;
	es_ra_overview(&summary, &info, setRetroAchievementsInfo);
	return info;
}
