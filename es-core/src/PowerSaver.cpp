#include "PowerSaver.h"

#include "AudioManager.h"
#include "Settings.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"
#include <SDL3/SDL.h>
#include "math/Misc.h"

namespace
{
	EsCorePowerSaver* const sSaver = es_core_power_new();
	int sPushEventID = -1;

	bool powerSaverEnabled()
	{
		return Settings::PowerSaverMode() != "disabled";
	}
}   // namespace

void PowerSaver::pushRefreshEvent()
{
	if (!es_core_power_wants_refresh_event(sSaver))
		return;

	if (sPushEventID == -1)
		sPushEventID = SDL_RegisterEvents(1);

	SDL_Event ev{};
	ev.type = sPushEventID;
	if (SDL_PushEvent(&ev) > 0)
		es_core_power_mark_pushed(sSaver);
}

void PowerSaver::resetRefreshEvent()
{
	es_core_power_reset_refresh_event(sSaver);
}

void PowerSaver::init()
{
	setState(true);
	updateMode();
}

int PowerSaver::getTimeout()
{
	return es_core_power_get_timeout(sSaver);
}

void PowerSaver::updateTimeouts()
{
	auto settings = Settings::getInstance();
	const std::string behavior = settings->getString("ScreenSaverBehavior");
	es_core_power_update_timeouts(sSaver, Utils::RustText::view(behavior), Settings::ScreenSaverTime(), settings->getInt("ScreenSaverSwapVideoTimeout"), settings->getInt("ScreenSaverSwapImageTimeout"));
}

PowerSaver::mode PowerSaver::getMode()
{
	return static_cast<mode>(es_core_power_get_mode(sSaver));
}

void PowerSaver::updateMode()
{
	auto settings = Settings::getInstance();
	const std::string powerMode = Settings::PowerSaverMode();
	const std::string behavior = settings->getString("ScreenSaverBehavior");
	es_core_power_update_mode(sSaver, Utils::RustText::view(powerMode), Utils::RustText::view(behavior), Settings::ScreenSaverTime(), settings->getInt("ScreenSaverSwapVideoTimeout"), settings->getInt("ScreenSaverSwapImageTimeout"));
}

bool PowerSaver::getState()
{
	return es_core_power_get_state(sSaver);
}

void PowerSaver::setState(bool state)
{
	if (es_core_power_set_state(sSaver, state, powerSaverEnabled()))
		pushRefreshEvent();
}

void PowerSaver::pause()
{
	es_core_power_pause(sSaver);
}

void PowerSaver::resume()
{
	if (es_core_power_resume(sSaver, powerSaverEnabled()))
		pushRefreshEvent();
}

void PowerSaver::lock(bool state)
{
	if (es_core_power_lock(sSaver, state, powerSaverEnabled()))
		pushRefreshEvent();
}

void PowerSaver::runningScreenSaver(bool state)
{
	if (es_core_power_running_screen_saver(sSaver, state))
		setState(!state);
}

bool PowerSaver::isScreenSaverActive()
{
	return es_core_power_is_screen_saver_active(sSaver);
}
