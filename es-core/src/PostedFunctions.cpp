#include "PostedFunctions.h"

#include <algorithm>
#include <iterator>
#include <utility>

void PostedFunctions::add(const std::function<void()>& function, const void* owner)
{
	const std::scoped_lock lock(mMutex);
	mNext.push_back({ function, owner });
}

void PostedFunctions::forget(const void* owner)
{
	if (owner == nullptr)
		return;

	const std::scoped_lock lock(mMutex);
	const auto isOwned = [owner](const Posted& posted)
	{ return posted.owner == owner; };
	std::erase_if(mNext, isOwned);
	std::erase_if(mRunning, isOwned);
}

void PostedFunctions::run()
{
	std::unique_lock lock(mMutex);
	std::ranges::move(mNext, std::back_inserter(mRunning));
	mNext.clear();

	while (!mRunning.empty())
	{
		const Posted posted = std::move(mRunning.front());
		mRunning.pop_front();

		lock.unlock();
		posted.function();
		lock.lock();
	}
}
