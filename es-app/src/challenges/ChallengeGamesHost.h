#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGE_GAMES_HOST_H
#define ES_APP_CHALLENGES_CHALLENGE_GAMES_HOST_H

// What the remaining rules of the games of the challenges need from C++: the files of a system,
// the loaded games of Versus and the MD5 of ApiSystem.

class Challenge;
class FileData;

// The game of the player for a challenge, or null
FileData* findChallengeGame(const Challenge& challenge);

// Whether the game is the right version of the challenge
bool isChallengeRightVersion(const Challenge& challenge, FileData* game);

#endif   // ES_APP_CHALLENGES_CHALLENGE_GAMES_HOST_H
