#pragma once
#ifndef ES_CORE_POSTED_FUNCTIONS_H
#define ES_CORE_POSTED_FUNCTIONS_H

#include <deque>
#include <functional>
#include <mutex>

// What the other threads ask the one of the interface to do. Each function can have an owner: once it is forgotten,
// none of its functions runs, even if the owner was deleted by one that was posted at the same time.
class PostedFunctions
{
  public:
	void add(const std::function<void()>& function, const void* owner);
	void forget(const void* owner);
	void run();   // those that are there now: the ones that they post wait for the next time

  private:
	struct Posted
	{
		std::function<void()> function;
		const void* owner;
	};

	std::mutex mMutex;
	std::deque<Posted> mNext;
	std::deque<Posted> mRunning;
};

#endif   // ES_CORE_POSTED_FUNCTIONS_H
