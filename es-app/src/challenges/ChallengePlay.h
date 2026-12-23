#pragma once
#ifndef ES_APP_CHALLENGES_CHALLENGE_PLAY_H
#define ES_APP_CHALLENGES_CHALLENGE_PLAY_H

#include "challenges/Challenge.h"

#include <memory>
#include <string>

class Window;
struct LaunchGameOptions;

namespace es::launcher
{
	class Launch;
}

// What a launch does for its challenge, from before the game to the page after it. Does nothing without a challenge.
class ChallengePlay
{
  public:
	ChallengePlay(Window* window, const LaunchGameOptions& options);

	// False, with a message, when the score of this game cannot be read
	bool start(const es::launcher::Launch* launch);

	// Once the game is closed: saves its scores
	void finish();
	void show() const;

  private:
	Window* mWindow;
	const LaunchGameOptions& mOptions;
	std::unique_ptr<ChallengeSession> mSession;
	std::string mNews;
};

#endif   // ES_APP_CHALLENGES_CHALLENGE_PLAY_H
