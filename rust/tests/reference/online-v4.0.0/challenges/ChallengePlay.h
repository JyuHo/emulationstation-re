#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGE_PLAY_H
#define ES_APP_CHALLENGES_CHALLENGE_PLAY_H

#include "LaunchFollower.h"
#include "challenges/Challenge.h"

// The launch of a challenge: a game whose score cannot be read does not start
class ChallengePlay : public LaunchFollower
{
  public:
	ChallengePlay(Window* window, const LaunchGameOptions& options);

	bool start(const es::launcher::Launch* launch) override;
	void finish() override;
	void show() const override;

  private:
	Window* mWindow;
	const LaunchGameOptions& mOptions;
	std::unique_ptr<ChallengeSession> mSession;
	std::string mNews;
};

#endif   // ES_APP_CHALLENGES_CHALLENGE_PLAY_H
