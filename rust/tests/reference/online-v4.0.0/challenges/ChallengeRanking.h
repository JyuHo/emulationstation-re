#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGE_RANKING_H
#define ES_APP_CHALLENGES_CHALLENGE_RANKING_H

#include "challenges/Challenges.h"

#include <string>
#include <vector>

// The ranking of the challenges of ES, on the server of ES-ONLINE. These functions wait for the server: they are not for
// the thread of the interface.
namespace ChallengeRanking
{
	// Gives the best run of a player who has a profile, then reads the scores. The server keeps their best one: giving it
	// again changes nothing.
	Challenges::Ranking ask(const Challenge& challenge, const std::vector<ChallengeRun>& runs);
}   // namespace ChallengeRanking

#endif   // ES_APP_CHALLENGES_CHALLENGE_RANKING_H
