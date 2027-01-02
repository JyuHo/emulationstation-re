#pragma once
#ifndef ES_RUST_ONLINE_CHALLENGES_H
#define ES_RUST_ONLINE_CHALLENGES_H

// The challenges with their servers, and what a page shows of the other players. The code is in rust/es-utils/src/online_play

#include "es_rust.h"

extern "C"
{
	struct EsOnlinePlayHost;

	// Where the definitions are, one in each .json file
	struct EsChallengeFolders
	{
		EsText cache;   // the last list of a server goes there
		EsText player;
		EsText official;
	};

	// These two wait for the servers: they are not for the thread of the interface. "source" is a Challenge::Source, each challenge
	// is for es_challenge_close, and "error" is a text for the player
	void es_challenges_load(const EsOnlinePlayHost* host, const EsChallengeFolders* folders, void* out,
	    void (*add)(void* out, EsChallenge* challenge, uint8_t source), void* error, EsAppend append);
	// Sends the best run that the server does not have, then gives its ranking
	EsChallengeOwn es_challenges_synchronize(const EsOnlinePlayHost* host, EsText history, const EsChallenge* challenge, uint8_t source,
	    void* out, EsAddChallengeScore add, void* error, EsAppend append);

	// How many players wait for each game. Does not wait for the server
	struct EsVersusPlayers;
	EsVersusPlayers* es_versus_open_players(const EsOnlinePlayHost* host);
	bool es_versus_update_players(EsVersusPlayers* players, int32_t milliseconds);   // true when there is a new answer
	uint32_t es_versus_players_of(const EsVersusPlayers* players, const EsVersus* versus);   // 0 when nobody knows
	void es_versus_close_players(EsVersusPlayers* players);

	// The best players of a game. Does not wait for the server either
	struct EsVersusBest;
	enum class EsVersusBestState : uint8_t
	{
		Asking,
		Ready,
		Failed
	};
	EsVersusBest* es_versus_open_best(const EsOnlinePlayHost* host, const EsVersus* versus);
	// Gives the players once, when it is ready: not to call afterwards
	EsVersusBestState es_versus_update_best(EsVersusBest* best, EsVersusOwnRank* own, void* out, EsAddVersusRanked add);
	void es_versus_close_best(EsVersusBest* best);
}

#endif   // ES_RUST_ONLINE_CHALLENGES_H
