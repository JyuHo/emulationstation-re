#include "PowerSaver.h"

#include "AudioManager.h"
#include "Settings.h"
#include "es_rust_window.h"
#include "utils/RustText.h"
#include <SDL3/SDL.h>
#include "math/Misc.h"

bool PowerSaver::mState = false;
bool PowerSaver::mRunningScreenSaver = false;

int PowerSaver::mWakeupTimeout = -1;
int PowerSaver::mScreenSaverTimeout = -1;
PowerSaver::mode PowerSaver::mMode = PowerSaver::DISABLED;

bool PowerSaver::mHasPushedEvent = false;
int PowerSaver::mPushEventID = -1;
int PowerSaver::mPauseCounter = 0;

void PowerSaver::pushRefreshEvent()
{
	if (mHasPushedEvent || !mState)
		return;

	if (mPushEventID == -1)
		mPushEventID = SDL_RegisterEvents(1);

	SDL_Event ev {};
	ev.type = mPushEventID;
	if (SDL_PushEvent(&ev) > 0)
		mHasPushedEvent = true;
}

void PowerSaver::resetRefreshEvent()
{
	mHasPushedEvent = false;
}

void PowerSaver::init()
{
	setState(true);
	updateMode();
}

int PowerSaver::getTimeout()
{
	 if (mMode == INSTANT || mMode == ENHANCED)
		 return mRunningScreenSaver ? mWakeupTimeout : mScreenSaverTimeout;

	 return 40; // 1000;
}

void PowerSaver::updateTimeouts()
{
	auto settings = Settings::getInstance();
	const std::string behavior = settings->getString("ScreenSaverBehavior");
	const EsScreensaverTimes times = { Utils::RustText::view(behavior), Settings::ScreenSaverTime(), settings->getInt("ScreenSaverSwapVideoTimeout"), settings->getInt("ScreenSaverSwapImageTimeout") };
	const EsPowerTimeouts timeouts = es_power_timeouts(getMode(), &times);
	mScreenSaverTimeout = timeouts.start;
	mWakeupTimeout = timeouts.next;
}

PowerSaver::mode PowerSaver::getMode()
{
	return mMode;
}

void PowerSaver::updateMode()
{
	mMode = static_cast<mode>(es_power_mode(Utils::RustText::view(Settings::PowerSaverMode())));
	updateTimeouts();
}

bool PowerSaver::getState()
{
	return mState;
}

void PowerSaver::setState(bool state)
{
	bool ps_enabled = Settings::PowerSaverMode() != "disabled";

	if (mState == ps_enabled && state)
		return;
	
	mState = ps_enabled && state;
	if (state)
		pushRefreshEvent(); // Exit SDL_WaitEventTimeout loop by sending an event
}

void PowerSaver::runningScreenSaver(bool state)
{
	mRunningScreenSaver = state;
	if (mWakeupTimeout < mMode)
	{
		// Disable PS if wake up time is less than mode as PS will never trigger
		setState(!state);
	}
}

bool PowerSaver::isScreenSaverActive()
{
	return mRunningScreenSaver;
}
