// Which file of the player is the game of a challenge

#include "challenges/Challenges.h"

#include "challenges/ChallengeGamesHost.h"

FileData* Challenges::findGame(const Challenge& challenge)
{
	return findChallengeGame(challenge);
}

bool Challenges::isRightVersion(const Challenge& challenge, FileData* game)
{
	return isChallengeRightVersion(challenge, game);
}
