#pragma once
#ifndef ES_RUST_ONLINE_VERSUS_H
#define ES_RUST_ONLINE_VERSUS_H

// Part of es_rust.h: the pages of Versus, the opponent, the ranking and the challenges
// (es-utils/src/online_versus.rs).

#include "es_rust_settings_page.h"

extern "C"
{
	void es_online_versus_order(const uint8_t* canPlay, size_t count, size_t* places);

	struct EsOnlineVersusCursor
	{
		size_t game;
		size_t action;
		bool inActions;
	};
	EsOnlineVersusCursor es_online_versus_move(EsOnlineVersusCursor cursor, int32_t x, int32_t y, size_t gameCount, size_t actionCount);
	struct EsOnlineVersusChoose
	{
		size_t action;
		bool inActions;
		bool run;
	};
	EsOnlineVersusChoose es_online_versus_choose(EsOnlineVersusCursor cursor, size_t actionCount);
	bool es_online_versus_back_closes(bool inActions, size_t gameCount);
	size_t es_online_versus_first(size_t game);
	void es_online_versus_file_name(EsText cartridge, EsText firstGame, void* out, EsAppend append);

	enum class EsOnlineVersusStateKind : uint8_t
	{
		Files,
		Waiting,
		Nobody,
	};
	struct EsOnlineVersusState
	{
		EsOnlineVersusStateKind kind;
		int32_t count;
	};
	EsOnlineVersusState es_online_versus_state(bool filesRight, int32_t waitingCount);
	EsRowLabel es_online_versus_nobody(void);

	enum class EsOnlineVersusActionKind : uint8_t
	{
		WhatIsMissing,
		QuickMatch,
		StopWaiting,
		WaitInBackground,
		PlayWithFriend,
		JoinWithCode,
	};
	struct EsOnlineVersusAction
	{
		EsOnlineVersusActionKind kind;
		EsRowLabel name;
		EsRowLabel details;
	};
	void es_online_versus_actions(bool hasGame, bool filesRight, bool filesDifferent, bool isWaiting, void* out, void (*add)(void* out, const EsOnlineVersusAction* action));

	int32_t es_online_opponent_patience(void);
	int32_t es_online_opponent_time(int32_t time, int32_t delta);
	int32_t es_online_opponent_left(int32_t time);
	int32_t es_online_opponent_seconds(int32_t leftMs);
	bool es_online_opponent_will_play(bool willPlay, int32_t x);
	bool es_online_opponent_accepts(bool willPlay);
	EsRowLabel es_online_opponent_connection(int32_t ping);
	EsRowLabel es_online_opponent_title(bool isCoop);

	struct EsOnlineRankingMove
	{
		size_t game;
		size_t first;
		bool changedGame;
	};
	EsOnlineRankingMove es_online_ranking_move(size_t game, size_t first, int32_t x, int32_t y, size_t gameCount, size_t playerCount);
	size_t es_online_ranking_first(size_t playerCount, size_t requested);
	enum class EsOnlineRankingState : uint8_t
	{
		Asking,
		Ready,
		Failed,
	};
	EsRowLabel es_online_ranking_empty(EsOnlineRankingState state);
	enum class EsOnlineRankingOwn : uint8_t
	{
		Known,
		Unplayed,
		Nothing,
	};
	EsOnlineRankingOwn es_online_ranking_own(bool known, EsOnlineRankingState state);
	EsRowLabel es_online_ranking_unplayed(void);
	EsRowLabel es_online_ranking_rules(void);
	enum class EsOnlineRankingFormat : uint8_t
	{
		Place,
		MatchBeforeOne,
		MatchBeforeMany,
		Points,
		Results,
	};
	EsRowLabel es_online_ranking_format(EsOnlineRankingFormat format);
	size_t es_online_ranking_color(size_t color, size_t colorCount);

	enum class EsOnlineChallengesTable : uint8_t
	{
		Runs,
		Official,
		Server,
	};
	EsOnlineChallengesTable es_online_challenges_table(bool isRanked, bool isOfficial, bool errorEmpty, bool hasScores, bool runsEmpty);
	struct EsOnlineChallengeRun
	{
		EsText time;
		EsText score;
		bool counts;
	};
	struct EsOnlineChallengeScore
	{
		EsText player;
		int64_t score;
		EsText shown;
	};
	struct EsOnlineChallengeRow
	{
		EsText rank;
		EsText name;
		EsText score;
		bool isPlayer;
	};
	typedef void (*EsAddChallengeRow)(void* out, const EsOnlineChallengeRow* row);
	void es_online_challenge_runs(const EsOnlineChallengeRun* runs, size_t count, void* out, EsAddChallengeRow add);
	void es_online_challenge_server_rows(const EsOnlineChallengeScore* scores, size_t count, EsText player, void* rankOut, EsAppend appendRank, void* out, EsAddChallengeRow add);
	void es_online_challenge_official_rows(const EsOnlineChallengeScore* scores, size_t count, uint32_t ownPlace, EsText ownShown, bool hasProfile, EsText profileName, void* rankOut, EsAppend appendRank, void* out, EsAddChallengeRow add);
	void es_online_challenge_visible(const uint8_t* isPlayer, size_t count, void* out, void (*add)(void* out, size_t row));
	int64_t es_online_challenges_move(size_t cursor, int32_t x, int32_t y, const size_t* shown, size_t count);
	bool es_online_challenge_has_score(size_t runsCount, bool firstCounts);
	bool es_online_challenge_should_sync(bool isRanked, bool alreadyRanked);

	enum class EsOnlineScoreOutcome : uint8_t
	{
		None,
		Win,
		Lose,
		Draw,
	};
	struct EsOnlineScoreInfo
	{
		EsOnlineScoreOutcome outcome;
		bool played;
		bool showDraws;
	};
	EsOnlineScoreInfo es_online_versus_score(uint32_t won, uint32_t lost, uint32_t drawn);
	EsRowLabel es_online_versus_score_text(EsOnlineScoreOutcome outcome);
}

#endif   // ES_RUST_ONLINE_VERSUS_H
