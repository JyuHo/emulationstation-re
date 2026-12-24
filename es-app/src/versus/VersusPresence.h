#pragma once
#ifndef ES_APP_VERSUS_VERSUS_PRESENCE_H
#define ES_APP_VERSUS_VERSUS_PRESENCE_H

#include <atomic>
#include <chrono>
#include <memory>

class Window;

// Tells a thread if the player can see ES: its interface stops during a game, and when it sleeps
class VersusPresence
{
  public:
	explicit VersusPresence(Window* window);

	bool isAway() const;   // to ask often

  private:
	using Clock = std::chrono::steady_clock;

	struct Sign
	{
		std::atomic<Clock::time_point> last = Clock::now();
		std::atomic<bool> isAsked = false;
	};
	Window* mWindow;
	std::shared_ptr<Sign> mSign = std::make_shared<Sign>();
};

#endif   // ES_APP_VERSUS_VERSUS_PRESENCE_H
