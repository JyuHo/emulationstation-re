#pragma once
#ifndef ES_APP_LAUNCH_FOLLOWER_H
#define ES_APP_LAUNCH_FOLLOWER_H

#include <memory>
#include <string>

class Window;
struct LaunchGameOptions;

namespace es::launcher
{
	class Launch;
}

// What a launch does for the kind of game it is: a challenge, or a match against a friend. Does nothing for the others.
class LaunchFollower
{
  public:
	static std::unique_ptr<LaunchFollower> create(Window* window, const LaunchGameOptions& options);

	virtual ~LaunchFollower() = default;

	// Before the game. False, with a message, when it must not start
	virtual bool start(const es::launcher::Launch* launch);

	// Once the game is closed, before ES is shown again
	virtual void finish() {}

	// The page after the game
	virtual void show() const {}

  protected:
	// Where RetroArch answers to ES, or 0
	static int commandPort(const es::launcher::Launch* launch);
	static void showError(Window* window, const std::string& message);
};

#endif   // ES_APP_LAUNCH_FOLLOWER_H
