#include "GameLaunchInput.h"

#include "ControlCenter.h"
#include "HotkeyExitWatcher.h"
#include "PadToKey.h"
#include "StateHotkey.h"
#include "bezel/GameBezel.h"

bool GameLaunch::isStopping(ControlCenter* controlCenter, HotkeyExitWatcher* exitWatcher, PadToKey* padToKey)
{
	if (padToKey != nullptr)
		padToKey->poll();

	const bool isClosing = (controlCenter != nullptr && controlCenter->quitRequested()) || (exitWatcher != nullptr && exitWatcher->exitRequested());
	if (isClosing && padToKey != nullptr)
		padToKey->stop();   // the next window would get the keys that are still down
	return isClosing;
}

void GameLaunch::tick(ControlCenter* controlCenter, GameBezel* gameBezel, StateHotkey* stateHotkey)
{
	if (controlCenter != nullptr)
		controlCenter->poll();
	if (gameBezel != nullptr)
		gameBezel->tick();
	if (stateHotkey != nullptr)
		stateHotkey->poll();
}
