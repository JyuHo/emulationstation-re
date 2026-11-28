#pragma once

#include "KeyboardMapping.h"

#include <es-launcher/LaunchContext.h>

#include <map>
#include <string>
#include <vector>

struct SDL_Joystick;

// Replays the keyboard keys of a pad-to-keyboard profile while an emulator runs.
//
// The profile is the .keys file edited from ES (system or game options); this reads it, polls
// the same controllers ES passed to the emulator, and injects the mapped keys through a uinput
// virtual keyboard. A mapping such as hotkey + start -> KEY_LEFTCTRL + KEY_Q therefore lets an
// emulator with keyboard-only shortcuts react to the pad.
//
// The pad is only read, not grabbed: a button used as a trigger still reaches the emulator.
class PadToKey
{
public:
	PadToKey(const KeyMappingFile& mapping, const std::vector<es::launcher::Controller>& controllers);
	~PadToKey();

	PadToKey(const PadToKey&) = delete;
	PadToKey& operator=(const PadToKey&) = delete;

	bool isEnabled() const { return mEnabled; }

	// Poll once; called from the emulator process loop, every ~50 ms.
	void poll();

	// Release the keys and destroy the virtual keyboard.
	void stop();

	// Linux input event code of a KEY_* name, 0 when the name is unknown.
	static int keyCode(const std::string& name);

private:
	struct Binding
	{
		es::launcher::InputBinding input;
		bool valid = false;
	};

	struct Action
	{
		std::vector<Binding> triggers;
		std::string mode;
		std::vector<int> keys;
		bool active = false;
	};

	struct Pad
	{
		SDL_Joystick* joystick = nullptr;
		std::vector<Action> actions;
	};

	void openKeyboard();
	void closeKeyboard();
	void emit(int code, int value);
	void pressKey(int code);
	void releaseKey(int code);
	bool pressed(SDL_Joystick* joystick, const Binding& binding) const;
	bool actionPressed(SDL_Joystick* joystick, const Action& action) const;
	void setAction(Action& action, bool active);

	std::vector<Pad> mPads;
	std::map<int, int> mKeyRefs;
	int mKeyboard = -1;
	bool mInitialized = false;
	bool mEnabled = false;
	bool mStopped = false;
};
