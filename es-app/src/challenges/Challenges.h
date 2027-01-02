#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGES_H
#define ES_APP_CHALLENGES_CHALLENGES_H

#include "challenges/Challenge.h"
#include "es_rust.h"

#include <memory>
#include <string>
#include <vector>

class FileData;

// The challenges of ES: the files of the player, and what their server gives. load() and synchronize() wait for the servers: they
// are not for the thread of the interface. The work is in rust/es-utils/src/online_play/challenges.rs
namespace Challenges
{
	static const char* const CONF_URL = "challenges.url";
	static const char* const CONF_PLAYER = "challenges.player";
	static const char* const CONF_TOKEN = "challenges.token";

	struct List
	{
		std::vector<std::shared_ptr<const Challenge>> challenges;   // the ones that can be played first
		std::string error;                                          // when the server does not answer
	};

	struct Ranking
	{
		std::vector<ChallengeScore> scores;
		EsChallengeOwn own{};   // for the server of ES-ONLINE: the other ones do not tell
		std::string error;
	};

	// The folder where the player can put definitions, one per .json file
	std::string folder();
	ChallengeHistory history();
	bool hasServer();

	// Asks the server, when there is one. The last list it gave is used when it does not answer.
	List load();

	// Sends the best run that the server does not have, then gives its ranking. Empty for a file of the player.
	Ranking synchronize(const Challenge& challenge);

	// The game of the player, or null when they do not have it
	FileData* findGame(const Challenge& challenge);

	// False when this version of the game is not the one of the challenge. Reads the whole file.
	bool isRightVersion(const Challenge& challenge, FileData* game);
}   // namespace Challenges

#endif   // ES_APP_CHALLENGES_CHALLENGES_H
