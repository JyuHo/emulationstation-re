#pragma once
#ifndef ES_CORE_POWER_SAVER_H
#define ES_CORE_POWER_SAVER_H

class PowerSaver
{
public:
	enum mode : int { DISABLED = -1, INSTANT = 200, ENHANCED = 3000, DEFAULT = 10000 };

	static void pushRefreshEvent();
	static void resetRefreshEvent();

	// Call when you want PS to reload all state and settings
	static void init();

	// Get timeout to wake up from for the next event
	static int getTimeout();
	// Update currently set timeouts after User changes Timeout settings
	static void updateTimeouts();

	// Use this to check which mode you are in or get the mode timeout
	static mode getMode();
	// Called when user changes mode from Settings
	static void updateMode();

	// Get current state of PS. Not to be confused with Mode
	static bool getState();
	// State is used to temporarily pause and resume PS
	

	// Paired calls when you want to pause PS briefly till you finish animating
	// or processing over cycles
	static void pause();
	static void resume();
	static void lock(bool state);

	// This is used by ScreenSaver to let PS know when to switch to SS timeouts
	static void runningScreenSaver(bool state);
	static bool isScreenSaverActive();

private:
  static void setState(bool state);
};

#endif // ES_CORE_POWER_SAVER_H
