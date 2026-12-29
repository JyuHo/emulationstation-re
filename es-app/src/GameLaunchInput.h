#pragma once

class ControlCenter;
class GameBezel;
class HotkeyExitWatcher;
class PadToKey;
class StateHotkey;

// What a game launch polls while its command runs.
namespace GameLaunch
{
	// Polls the pad-to-keyboard and says whether the control center or the exit hotkey asked to stop.
	bool isStopping(ControlCenter* controlCenter, HotkeyExitWatcher* exitWatcher, PadToKey* padToKey);
	// Polls what runs alongside the game: the control center, the bezel and the save-state hotkey.
	void tick(ControlCenter* controlCenter, GameBezel* gameBezel, StateHotkey* stateHotkey);
}   // namespace GameLaunch
