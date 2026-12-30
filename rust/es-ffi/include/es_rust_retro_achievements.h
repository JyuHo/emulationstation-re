#pragma once
#ifndef ES_RUST_RETRO_ACHIEVEMENTS_H
#define ES_RUST_RETRO_ACHIEVEMENTS_H

// Part of es_rust.h: the answers of the RetroAchievements API (es-utils/src/retro_achievements.rs).

#include "es_rust_text.h"

extern "C"
{
	struct EsRaGame;
	struct EsRaSummary;

	enum EsRaGameInt : uint32_t
	{
		ES_RA_GAME_ID,
		ES_RA_GAME_CONSOLE_ID,
		ES_RA_GAME_FORUM_TOPIC_ID,
		ES_RA_GAME_FLAGS,
		ES_RA_GAME_NUM_ACHIEVEMENTS,
		ES_RA_GAME_NUM_AWARDED_TO_USER,
		ES_RA_GAME_NUM_AWARDED_TO_USER_HARDCORE,
	};
	enum EsRaGameText : uint32_t
	{
		ES_RA_GAME_TITLE,
		ES_RA_GAME_IMAGE_ICON,
		ES_RA_GAME_IMAGE_TITLE,
		ES_RA_GAME_IMAGE_INGAME,
		ES_RA_GAME_IMAGE_BOX_ART,
		ES_RA_GAME_PUBLISHER,
		ES_RA_GAME_DEVELOPER,
		ES_RA_GAME_GENRE,
		ES_RA_GAME_RELEASED,
		ES_RA_GAME_CONSOLE_NAME,
		ES_RA_GAME_NUM_DISTINCT_PLAYERS_CASUAL,
		ES_RA_GAME_NUM_DISTINCT_PLAYERS_HARDCORE,
		ES_RA_GAME_USER_COMPLETION,
		ES_RA_GAME_USER_COMPLETION_HARDCORE,
	};
	enum EsRaAchievementText : uint32_t
	{
		ES_RA_ACHIEVEMENT_ID,
		ES_RA_ACHIEVEMENT_NUM_AWARDED,
		ES_RA_ACHIEVEMENT_NUM_AWARDED_HARDCORE,
		ES_RA_ACHIEVEMENT_TITLE,
		ES_RA_ACHIEVEMENT_DESCRIPTION,
		ES_RA_ACHIEVEMENT_POINTS,
		ES_RA_ACHIEVEMENT_TRUE_RATIO,
		ES_RA_ACHIEVEMENT_AUTHOR,
		ES_RA_ACHIEVEMENT_DATE_MODIFIED,
		ES_RA_ACHIEVEMENT_DATE_CREATED,
		ES_RA_ACHIEVEMENT_BADGE_NAME,
		ES_RA_ACHIEVEMENT_DATE_EARNED,
		ES_RA_ACHIEVEMENT_DATE_EARNED_HARDCORE,
	};

	struct EsRaGame* es_ra_game_parse(EsText json);
	void es_ra_game_free(struct EsRaGame* game);
	int32_t es_ra_game_int(const struct EsRaGame* game, uint32_t field);
	void es_ra_game_text(const struct EsRaGame* game, uint32_t field, void* out, EsAppend append);
	size_t es_ra_game_achievements_count(const struct EsRaGame* game);
	int32_t es_ra_game_achievement_display_order(const struct EsRaGame* game, size_t index);
	void es_ra_game_achievement_text(const struct EsRaGame* game, size_t index, uint32_t field, void* out, EsAppend append);

	enum EsRaSummaryText : uint32_t
	{
		ES_RA_SUMMARY_MEMBER_SINCE,
		ES_RA_SUMMARY_RICH_PRESENCE_MSG,
		ES_RA_SUMMARY_LAST_GAME_ID,
		ES_RA_SUMMARY_CONTRIB_COUNT,
		ES_RA_SUMMARY_CONTRIB_YIELD,
		ES_RA_SUMMARY_TOTAL_TRUE_POINTS,
		ES_RA_SUMMARY_TOTAL_SOFTCORE_POINTS,
		ES_RA_SUMMARY_TOTAL_POINTS,
		ES_RA_SUMMARY_PERMISSIONS,
		ES_RA_SUMMARY_UNTRACKED,
		ES_RA_SUMMARY_ID,
		ES_RA_SUMMARY_USER_WALL_ACTIVE,
		ES_RA_SUMMARY_MOTTO,
		ES_RA_SUMMARY_RANK,
		ES_RA_SUMMARY_TOTAL_RANKED,
		ES_RA_SUMMARY_POINTS,
		ES_RA_SUMMARY_USER_PIC,
		ES_RA_SUMMARY_STATUS,
	};
	enum EsRaRecentGameText : uint32_t
	{
		ES_RA_RECENT_GAME_GAME_ID,
		ES_RA_RECENT_GAME_CONSOLE_ID,
		ES_RA_RECENT_GAME_CONSOLE_NAME,
		ES_RA_RECENT_GAME_TITLE,
		ES_RA_RECENT_GAME_IMAGE_ICON,
		ES_RA_RECENT_GAME_LAST_PLAYED,
		ES_RA_RECENT_GAME_MY_VOTE,
	};
	enum EsRaAwardInt : uint32_t
	{
		ES_RA_AWARD_NUM_POSSIBLE_ACHIEVEMENTS,
		ES_RA_AWARD_POSSIBLE_SCORE,
		ES_RA_AWARD_NUM_ACHIEVED,
		ES_RA_AWARD_SCORE_ACHIEVED,
		ES_RA_AWARD_NUM_ACHIEVED_HARDCORE,
		ES_RA_AWARD_SCORE_ACHIEVED_HARDCORE,
	};
	enum EsRaRecentAchievementText : uint32_t
	{
		ES_RA_RECENT_ACHIEVEMENT_ID,
		ES_RA_RECENT_ACHIEVEMENT_GAME_ID,
		ES_RA_RECENT_ACHIEVEMENT_GAME_TITLE,
		ES_RA_RECENT_ACHIEVEMENT_DESCRIPTION,
		ES_RA_RECENT_ACHIEVEMENT_POINTS,
		ES_RA_RECENT_ACHIEVEMENT_BADGE_NAME,
		ES_RA_RECENT_ACHIEVEMENT_IS_AWARDED,
		ES_RA_RECENT_ACHIEVEMENT_DATE_AWARDED,
		ES_RA_RECENT_ACHIEVEMENT_HARDCORE_ACHIEVED,
	};

	struct EsRaSummary* es_ra_summary_parse(EsText json);
	void es_ra_summary_free(struct EsRaSummary* summary);
	int32_t es_ra_summary_recently_played_count(const struct EsRaSummary* summary);
	void es_ra_summary_text(const struct EsRaSummary* summary, uint32_t field, void* out, EsAppend append);
	size_t es_ra_summary_recently_played_count_items(const struct EsRaSummary* summary);
	void es_ra_summary_recent_game_text(const struct EsRaSummary* summary, size_t index, uint32_t field, void* out, EsAppend append);
	size_t es_ra_summary_award_count(const struct EsRaSummary* summary);
	void es_ra_summary_award_key(const struct EsRaSummary* summary, size_t index, void* out, EsAppend append);
	int32_t es_ra_summary_award_int(const struct EsRaSummary* summary, size_t index, uint32_t field);
	size_t es_ra_summary_recent_achievements_game_count(const struct EsRaSummary* summary);
	void es_ra_summary_recent_achievements_game_key(const struct EsRaSummary* summary, size_t index, void* out, EsAppend append);
	size_t es_ra_summary_recent_achievements_count(const struct EsRaSummary* summary, size_t game);
	void es_ra_summary_recent_achievement_text(const struct EsRaSummary* summary, size_t game, size_t index, uint32_t field, void* out, EsAppend append);

	bool es_ra_rank_parse(EsText json, int32_t* score, int32_t* softcoreScore, int32_t* totalRanked, void* rank, EsAppend append);
	bool es_ra_login_parse(EsText json, EsText fallback, void* out, EsAppend append);
}

#endif   // ES_RUST_RETRO_ACHIEVEMENTS_H
