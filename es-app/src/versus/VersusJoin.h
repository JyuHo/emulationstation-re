#pragma once
#ifndef ES_APP_VERSUS_VERSUS_JOIN_H
#define ES_APP_VERSUS_VERSUS_JOIN_H

#include "versus/VersusMatch.h"

#include <memory>
#include <string>

class FileData;

// What the player who types a code finds: a match, or what is wrong. It is said here, rather than by the emulator once the
// game runs.
struct VersusJoin
{
	std::shared_ptr<VersusMatch> match;
	FileData* game = nullptr;
	std::string error;
	std::string question;   // when the files are not the same

	// Compares the files of this player with the ones of the host, for the game "versus". The match is still to be made.
	static VersusJoin check(const Versus& versus, FileData* game, const EsVersusPrints& theirs);
};

#endif   // ES_APP_VERSUS_VERSUS_JOIN_H
