#pragma once
#ifndef ES_RUST_CHALLENGE_APP_H
#define ES_RUST_CHALLENGE_APP_H

// The remaining rules of the challenges (es-utils/src/challenge_app.rs): server address and
// cache, folders of definitions, order, sent run, and the game of the player. C++ keeps the
// files, the HTTP requests and the Challenge objects.

#include "es_rust_text.h"

#include <stddef.h>
#include <stdint.h>

extern "C"
{
	struct EsChallenge;
	struct EsVersus;

	// <cacheRoot>/challenges/<md5(trim(serverUrl))>.json
	void es_challenges_cache_path(EsText cacheRoot, EsText serverUrl, void* out, EsAppend append);

	// The address without spaces around it nor slashes at its end, or nothing if not http(s)
	void es_challenges_normalize_url(EsText url, void* out, EsAppend append);

	// The .json files among `paths`, sorted as std::sort sorts std::string. `add` receives each
	// name as one item. A null list or count 0 gives nothing.
	void es_challenges_json_files(const EsText* paths, size_t count, void* out, EsAppend add);

	// The JSON body posted for a run: key, player, score, seconds, finished, time
	void es_challenges_send_body(EsText key, EsText player, int64_t score, int64_t seconds, bool finished, int64_t time, void* out, EsAppend append);

	// The places of the kept challenges (the first of each id, then the ones that end first) and
	// how many they are. A null list, null output or a null item gives 0.
	size_t es_challenges_order(const EsChallenge* const* items, size_t count, size_t* out);

	// What `Challenges::findGame` needs from C++. Handles are opaque.
	struct EsChallengesFindHost
	{
		void* context;

		// The definitions of VersusGames::load(), in their order; lazy when there is a list
		const EsVersus* const* (*versusList)(void* context, size_t* count);
		// VersusGames::findGame for one of them, or null
		void* (*findVersusGame)(void* context, const EsVersus* versus);

		// The files of SystemData::getSystem(system)->getRootFolder()->getFilesRecursive(GAME).
		// listFiles returns false when the system or its root is absent; the other callbacks use
		// the list it filled.
		bool (*listFiles)(void* context, EsText system);
		size_t (*fileCount)(void* context);
		void* (*fileAt)(void* context, size_t index);
		bool (*isRemote)(void* context, void* file);
		void (*filePath)(void* context, void* file, void* out, EsAppend append);
	};

	// The game of the challenge, or null
	void* es_challenges_find_game(const EsChallenge* challenge, const EsChallengesFindHost* host);

	// What `Challenges::isRightVersion` needs from C++
	struct EsChallengesVersionHost
	{
		void* context;

		// VersusGames::load(), lazy
		const EsVersus* const* (*versusList)(void* context, size_t* count);
		// VersusFiles::check(versus, game).isRight()
		bool (*versusFilesRight)(void* context, const EsVersus* versus);
		// ApiSystem::getMD5(path, inArchive)
		void (*md5)(void* context, bool inArchive, void* out, EsAppend append);
	};

	// Whether the game is the right version of the challenge
	bool es_challenges_is_right_version(const EsChallenge* challenge, const EsChallengesVersionHost* host);
}

#endif   // ES_RUST_CHALLENGE_APP_H
