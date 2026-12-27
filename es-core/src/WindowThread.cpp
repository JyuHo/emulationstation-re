#include "Window.h"

#include "PowerSaver.h"

void Window::unregisterPostedFunctions(void* data)
{
	mPosted.forget(data);
}

void Window::postToUiThread(const std::function<void()>& func, void* data)
{
	mPosted.add(func, data);
	mHasPosted = true;

	// In power saver standby the main loop blocks in SDL_WaitEventTimeout
	// until the screensaver timeout: wake it, or the function waits for input.
	PowerSaver::pushRefreshEvent();
}

bool Window::isSleeping()
{
	if (mHasPosted.exchange(false) && (mSleeping || !PowerSaver::getState()))
	{
		mSleeping = false;
		mTimeSinceLastInput = 0;
	}
	return mSleeping;
}
