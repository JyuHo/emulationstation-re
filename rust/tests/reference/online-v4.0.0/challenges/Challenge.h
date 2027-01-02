#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGE_H
#define ES_APP_CHALLENGES_CHALLENGE_H

#include "es_rust.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// A game to play for the best score, or the best time. The definition says which game, when, and where its score is in the memory.
// The work is done in Rust: rust/es-utils/src/challenge*.rs.
class Challenge
{
  public:
	enum class State
	{
		Running,
		Coming,
		Over
	};

	// Who gave the definition, and so where its scores go
	enum class Source
	{
		Player,     // a file of theirs: nowhere
		Official,   // ES: the server of ES-ONLINE
		Server      // the server of the player: there
	};

	// The right definitions of a JSON text: one, or the list of a server. The errors tell about the others.
	static std::vector<std::shared_ptr<const Challenge>> read(std::string_view json, Source source, std::vector<std::string>& errors);

	Challenge(EsChallenge* challenge, Source source);

	const std::string id;
	const std::string name;
	const std::string description;
	const std::string genre;   // fight, race, action, or nothing
	const std::string system;
	const std::string core;
	const Source source;
	const bool isTimed;   // the score is a time, and the lowest one is the best

	std::vector<std::string> games() const;    // names of files, without extension
	std::vector<std::string> hashes() const;   // MD5, none when any file is right
	std::map<std::string, std::string, std::less<>> coreOptions() const;

	// "days" are the ones left before it starts or ends, or -1
	State state(int64_t& days) const;

	// As the game shows it
	std::string show(int64_t score) const;

	bool isRanked() const
	{
		return source != Source::Player;
	}

	const EsChallenge* get() const
	{
		return mChallenge.get();
	}

  private:
	Challenge(EsChallenge* challenge, const EsChallengeInfo& info, Source source);

	std::unique_ptr<EsChallenge, void (*)(EsChallenge*)> mChallenge;
};

// A run of the player
struct ChallengeRun
{
	std::string key;       // its own name, so that a server counts it once
	std::string refused;   // why it does not count: "continue", "settings" or nothing
	int64_t time = 0;
	int64_t score = 0;
	int64_t seconds = 0;
	bool finished = false;
	bool sent = false;

	bool counts() const
	{
		return refused.empty();
	}
};

struct ChallengeScore
{
	std::string player;
	int64_t score = 0;
	bool finished = false;
};

// The runs of the player, in one file for all the challenges
class ChallengeHistory
{
  public:
	explicit ChallengeHistory(const std::string& path)
	    : mPath(path) {}

	// Best first, then the ones that do not count
	std::vector<ChallengeRun> runs(const std::string& challengeId, bool isTimed = false) const;
	bool markSent(const std::string& key) const;

	const std::string& path() const
	{
		return mPath;
	}

  private:
	std::string mPath;
};

// Follows a game from before its start until it is closed, then adds its runs to the history
class ChallengeSession
{
  public:
	struct Messages
	{
		std::string started;
		std::string continued;
		std::string settings;   // for a definition that does not say what is wrong
		std::string rank;       // before the number
	};

	// "scores" are the ones of the ranking
	ChallengeSession(std::shared_ptr<const Challenge> challenge, uint16_t port, const std::vector<int64_t>& scores, const Messages& messages);
	~ChallengeSession();
	ChallengeSession(const ChallengeSession&) = delete;
	ChallengeSession& operator=(const ChallengeSession&) = delete;

	bool isRunning() const
	{
		return mWatch != nullptr;
	}
	EsChallengeSession finish(const ChallengeHistory& history);

	static uint16_t freePort()
	{
		return es_challenge_port();
	}   // 0 when there is none

  private:
	std::shared_ptr<const Challenge> mChallenge;
	EsChallengeWatch* mWatch;
};

// The ranking that a server gives, best first. False when it cannot be read
bool readChallengeScores(std::string_view json, std::vector<ChallengeScore>& scores, bool isTimed = false);

#endif   // ES_APP_CHALLENGES_CHALLENGE_H
