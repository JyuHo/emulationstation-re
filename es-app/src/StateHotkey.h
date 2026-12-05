#pragma once
#ifndef ES_APP_STATE_HOTKEY_H
#define ES_APP_STATE_HOTKEY_H

#include <chrono>
#include <string>

// Loads a state in an emulator that has no command-line option for it. Azahar
// loads the newest non-quick slot with Ctrl+V (Quick Load with Ctrl+F2); its
// CST header timestamp decides which slot is newest.
class StateHotkey
{
  public:
	StateHotkey(const std::string& fileName, int slot, const std::string& emulator);

	bool enabled() const
	{
		return mEnabled;
	}
	void poll();

  private:
	bool bumpStateTime();

	bool mEnabled = false;
	bool mSent = false;
	int mSlot = -1;
	std::string mFileName;
	std::chrono::steady_clock::time_point mStart;
};

#endif
