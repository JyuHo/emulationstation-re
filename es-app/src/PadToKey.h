#pragma once

#include "KeyboardMapping.h"
#include "es_rust_game_pads.h"

#include <es-launcher/LaunchContext.h>

#include <memory>
#include <vector>

struct SDL_Joystick;

// Replays the keyboard keys and mouse actions of a pad-to-keyboard profile while an emulator
// runs.
//
// The profile is the .keys file edited from ES (system or game options); this reads it, polls
// the same controllers ES passed to the emulator, and injects the mapped keys and mouse events
// through uinput devices. A mapping such as hotkey + start -> KEY_LEFTCTRL + KEY_Q therefore lets
// an emulator with keyboard-only shortcuts react to the pad, and a "mouse" mapping turns an
// analog stick into the mouse cursor. What the pads press is decided in
// rust/es-utils/src/pad_to_key.rs: here are the pads and the virtual devices.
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

  private:
	void openPads(const KeyMappingFile& mapping, const std::vector<es::launcher::Controller>& controllers);
	void openKeyboard(const std::vector<int>& keys);
	void openMouse();
	void closeKeyboard();
	void closeMouse();
	void emit(int code, int value);
	void emitMouseButton(int code, int value);
	void emitMouseMove(int x, int y);

	static void sendEvent(void* padToKey, const EsPadEvent* event) noexcept;

	std::unique_ptr<EsPadKeys, void (*)(EsPadKeys*)> mKeys;
	std::vector<SDL_Joystick*> mPads;   // in the order of mKeys
	int mKeyboard = -1;
	int mMouse = -1;
	bool mInitialized = false;
	bool mEnabled = false;
	bool mStopped = false;
};
