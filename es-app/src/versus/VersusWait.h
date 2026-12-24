#pragma once
#ifndef ES_APP_VERSUS_VERSUS_WAIT_H
#define ES_APP_VERSUS_VERSUS_WAIT_H

#include "versus/Versus.h"

#include <memory>

class FileData;
class Window;

// Looks for an opponent while the player does something else in ES, then asks them. Leaves the queue during a game, and comes
// back afterwards. One search at a time, for an hour at most. For the thread of the interface.
namespace VersusWait
{
	void start(Window* window, const std::shared_ptr<const Versus>& versus, FileData* game);
	bool isRunning(const Versus& versus);
	void cancel();

	// When ES closes: the work has ended afterwards
	void stop();
}   // namespace VersusWait

#endif   // ES_APP_VERSUS_VERSUS_WAIT_H
