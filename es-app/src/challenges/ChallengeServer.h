#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGE_SERVER_H
#define ES_APP_CHALLENGES_CHALLENGE_SERVER_H

#include "challenges/Challenge.h"

#include <string>
#include <vector>

// The server that gives the challenges and keeps the ranking, chosen by the player. docs/challenges.md describes
// what it must answer. These functions wait for the server: they are not for the thread of the interface.
class ChallengeServer
{
  public:
	ChallengeServer(const std::string& url, const std::string& player, const std::string& token);

	// The JSON list of the challenges. False when the server does not answer, and "error" says why
	bool challenges(std::string& json, std::string& error) const;
	bool scores(const std::string& challengeId, std::vector<ChallengeScore>& scores, std::string& error) const;
	bool send(const std::string& challengeId, const ChallengeRun& run, std::string& error) const;

	// The address without what is useless at its end, or nothing when it is not a web address
	static std::string normalizeUrl(const std::string& url);

  private:
	bool ask(const std::string& path, const std::string& dataToPost, std::string& answer, std::string& error) const;

	std::string mUrl;
	std::string mPlayer;
	std::string mToken;
};

#endif   // ES_APP_CHALLENGES_CHALLENGE_SERVER_H
