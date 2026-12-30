#include "RetroAchievementsData.h"

#include "es_rust.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::view;

namespace
{
	std::string summaryText(const EsRaSummary* summary, EsRaSummaryText field)
	{
		std::string text;
		es_ra_summary_text(summary, field, &text, append);
		return text;
	}

	std::string recentGameText(const EsRaSummary* summary, size_t index, EsRaRecentGameText field)
	{
		std::string text;
		es_ra_summary_recent_game_text(summary, index, field, &text, append);
		return text;
	}

	std::string recentAchievementKey(const EsRaSummary* summary, size_t index)
	{
		std::string key;
		es_ra_summary_recent_achievements_game_key(summary, index, &key, append);
		return key;
	}

	std::string recentAchievementText(const EsRaSummary* summary, size_t game, size_t index, EsRaRecentAchievementText field)
	{
		std::string text;
		es_ra_summary_recent_achievement_text(summary, game, index, field, &text, append);
		return text;
	}

	RecentGame readRecentGame(const EsRaSummary* summary, size_t index)
	{
		RecentGame item;
		item.GameID = recentGameText(summary, index, ES_RA_RECENT_GAME_GAME_ID);
		item.ConsoleID = recentGameText(summary, index, ES_RA_RECENT_GAME_CONSOLE_ID);
		item.ConsoleName = recentGameText(summary, index, ES_RA_RECENT_GAME_CONSOLE_NAME);
		item.Title = recentGameText(summary, index, ES_RA_RECENT_GAME_TITLE);
		item.ImageIcon = recentGameText(summary, index, ES_RA_RECENT_GAME_IMAGE_ICON);
		item.LastPlayed = recentGameText(summary, index, ES_RA_RECENT_GAME_LAST_PLAYED);
		item.MyVote = recentGameText(summary, index, ES_RA_RECENT_GAME_MY_VOTE);
		return item;
	}

	Award readAward(const EsRaSummary* summary, size_t index)
	{
		Award item;
		item.NumPossibleAchievements = es_ra_summary_award_int(summary, index, ES_RA_AWARD_NUM_POSSIBLE_ACHIEVEMENTS);
		item.PossibleScore = es_ra_summary_award_int(summary, index, ES_RA_AWARD_POSSIBLE_SCORE);
		item.NumAchieved = es_ra_summary_award_int(summary, index, ES_RA_AWARD_NUM_ACHIEVED);
		item.ScoreAchieved = es_ra_summary_award_int(summary, index, ES_RA_AWARD_SCORE_ACHIEVED);
		item.NumAchievedHardcore = es_ra_summary_award_int(summary, index, ES_RA_AWARD_NUM_ACHIEVED_HARDCORE);
		item.ScoreAchievedHardcore = es_ra_summary_award_int(summary, index, ES_RA_AWARD_SCORE_ACHIEVED_HARDCORE);
		return item;
	}

	RecentAchievement readRecentAchievement(const EsRaSummary* summary, size_t game, size_t index)
	{
		RecentAchievement item;
		item.ID = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_ID);
		item.GameID = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_GAME_ID);
		item.GameTitle = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_GAME_TITLE);
		item.Description = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_DESCRIPTION);
		item.Points = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_POINTS);
		item.BadgeName = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_BADGE_NAME);
		item.IsAwarded = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_IS_AWARDED);
		item.DateAwarded = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_DATE_AWARDED);
		item.HardcoreAchieved = recentAchievementText(summary, game, index, ES_RA_RECENT_ACHIEVEMENT_HARDCORE_ACHIEVED);
		return item;
	}
}   // namespace

// The summary carries the player, the recent games, the awards and the recent achievements.
bool RetroAchievementsData::parseSummary(const std::string& json, UserSummary& ret)
{
	EsRaSummary* summary = es_ra_summary_parse(view(json));
	if (summary == nullptr)
		return false;

	ret.RecentlyPlayedCount = es_ra_summary_recently_played_count(summary);
	ret.MemberSince = summaryText(summary, ES_RA_SUMMARY_MEMBER_SINCE);
	ret.RichPresenceMsg = summaryText(summary, ES_RA_SUMMARY_RICH_PRESENCE_MSG);
	ret.LastGameID = summaryText(summary, ES_RA_SUMMARY_LAST_GAME_ID);
	ret.ContribCount = summaryText(summary, ES_RA_SUMMARY_CONTRIB_COUNT);
	ret.ContribYield = summaryText(summary, ES_RA_SUMMARY_CONTRIB_YIELD);
	ret.TotalTruePoints = summaryText(summary, ES_RA_SUMMARY_TOTAL_TRUE_POINTS);
	ret.TotalSoftcorePoints = summaryText(summary, ES_RA_SUMMARY_TOTAL_SOFTCORE_POINTS);
	ret.TotalPoints = summaryText(summary, ES_RA_SUMMARY_TOTAL_POINTS);
	ret.Permissions = summaryText(summary, ES_RA_SUMMARY_PERMISSIONS);
	ret.Untracked = summaryText(summary, ES_RA_SUMMARY_UNTRACKED);
	ret.ID = summaryText(summary, ES_RA_SUMMARY_ID);
	ret.UserWallActive = summaryText(summary, ES_RA_SUMMARY_USER_WALL_ACTIVE);
	ret.Motto = summaryText(summary, ES_RA_SUMMARY_MOTTO);
	ret.Rank = summaryText(summary, ES_RA_SUMMARY_RANK);
	ret.TotalRanked = summaryText(summary, ES_RA_SUMMARY_TOTAL_RANKED);
	ret.Points = summaryText(summary, ES_RA_SUMMARY_POINTS);
	ret.UserPic = summaryText(summary, ES_RA_SUMMARY_USER_PIC);
	ret.Status = summaryText(summary, ES_RA_SUMMARY_STATUS);

	const size_t playedCount = es_ra_summary_recently_played_count_items(summary);
	for (size_t i = 0; i < playedCount; ++i)
		ret.RecentlyPlayed.push_back(readRecentGame(summary, i));

	const size_t awardCount = es_ra_summary_award_count(summary);
	for (size_t i = 0; i < awardCount; ++i)
	{
		std::string gameID;
		es_ra_summary_award_key(summary, i, &gameID, append);
		ret.Awarded[gameID] = readAward(summary, i);
	}

	const size_t gameCount = es_ra_summary_recent_achievements_game_count(summary);
	for (size_t game = 0; game < gameCount; ++game)
	{
		const std::string gameID = recentAchievementKey(summary, game);
		const size_t count = es_ra_summary_recent_achievements_count(summary, game);
		for (size_t i = 0; i < count; ++i)
			ret.RecentAchievements[gameID].push_back(readRecentAchievement(summary, game, i));
	}

	es_ra_summary_free(summary);
	return true;
}
