#pragma once

#include "KeyboardMapping.h"

#include <es-launcher/LaunchContext.h>

#include <map>
#include <string>
#include <vector>

struct SDL_Joystick;

// Replays the keyboard keys and mouse actions of a pad-to-keyboard profile while an emulator
// runs.
//
// The profile is the .keys file edited from ES (system or game options); this reads it, polls
// the same controllers ES passed to the emulator, and injects the mapped keys and mouse events
// through uinput devices. A mapping such as hotkey + start -> KEY_LEFTCTRL + KEY_Q therefore lets
// an emulator with keyboard-only shortcuts react to the pad, and a "mouse" mapping turns an
// analog stick into the mouse cursor.
//
// The pad is only read, not grabbed: a button used as a trigger still reaches the emulator.
class PadToKey
{
  public:
	PadToKey(const KeyMappingFile& mapping, const std::vector<es::launcher::Controller>& controllers);
	~PadToKey();

	PadToKey(const PadToKey&) = delete;
	PadToKey& operator=(const PadToKey&) = delete;

	bool isEnabled() const
	{
		return mEnabled;
	}

	// Poll once; called from the emulator process loop, every ~50 ms.
	void poll();

	// Release the keys and buttons and destroy the virtual devices.
	void stop();

	// Linux input event code of a KEY_* or BTN_* name, 0 when the name is unknown.
	static int keyCode(const std::string& name);

  private:
	struct Binding
	{
		es::launcher::InputBinding input;
		bool valid = false;
	};

	struct MouseStick
	{
		int axisX = -1;
		int axisY = -1;
		int signX = 1;
		int signY = 1;
		double pendingX = 0.0;
		double pendingY = 0.0;
		bool valid = false;
	};

	struct Action
	{
		std::vector<Binding> triggers;
		std::string mode;
		std::vector<int> keys;
		std::vector<int> mouseButtons;
		bool active = false;
	};

	struct Pad
	{
		SDL_Joystick* joystick = nullptr;
		std::vector<Action> actions;
		MouseStick mouse;
	};

	void buildPad(const KeyMappingFile::PlayerMapping& playerMapping, const es::launcher::Controller& controller, Pad& pad);

	void openKeyboard();
	void openMouse();
	void closeKeyboard();
	void closeMouse();
	void emit(int code, int value);
	void emitMouseButton(int code, int value);
	void emitMouseMove(int x, int y);
	void pressKey(int code);
	void releaseKey(int code);
	void pressMouseButton(int code);
	void releaseMouseButton(int code);
	bool pressed(SDL_Joystick* joystick, const Binding& binding) const;
	bool actionPressed(SDL_Joystick* joystick, const Action& action) const;
	void setAction(Action& action, bool active);
	void moveMouse(Pad& pad);

	std::vector<Pad> mPads;
	std::map<int, int> mKeyRefs;
	std::map<int, int> mMouseRefs;
	int mKeyboard = -1;
	int mMouse = -1;
	bool mInitialized = false;
	bool mEnabled = false;
	bool mStopped = false;
};
