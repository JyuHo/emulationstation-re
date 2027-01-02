#include "versus/VersusPresence.h"

#include "Window.h"

VersusPresence::VersusPresence(Window* window)
    : mWindow(window)
{
}

bool VersusPresence::isAway() const
{
	constexpr auto patience = std::chrono::seconds(3);

	// the interface answers as soon as it runs
	if (!mSign->isAsked.exchange(true))
		mWindow->postToUiThread([sign = mSign]
		    {
			    sign->last = Clock::now();
			    sign->isAsked = false; });
	return Clock::now() - mSign->last.load() > patience;
}
