#pragma once

#include <es-launcher/LaunchContext.h>

#include <atomic>
#include <vector>

struct SDL_Joystick;
class Window;
class FileData;
class GuiControlCenter;

// The lightweight control center shown over a running game.
//
// ES keeps its window and renderer alive during a game when HideWindow is off. This watches the
// players' pads for hotkey + select, and raises that window over the game when they press it.
// The menu only has the few actions that do not need an emulator-specific backend: volume, quit
// the game and resume. It is read through SDL with the mapping the player made in ES, like
// HotkeyExitWatcher, so the emulator does not have to release the pads.
class ControlCenter
{
  public:
	ControlCenter(Window* window, FileData* game, const std::vector<es::launcher::Controller>& controllers);
	~ControlCenter();

	ControlCenter(const ControlCenter&) = delete;
	ControlCenter& operator=(const ControlCenter&) = delete;

	// False when no pad has both a hotkey and the select button.
	bool isEnabled() const
	{
		return !mPads.empty();
	}

	// Polled every 50 ms while the game runs, from ProcessStartInfo::tick.
	void poll();

	// True once the player chose "quit game"; runStoppable then closes the emulator.
	bool quitRequested() const
	{
		return mQuitRequested;
	}

  private:
	struct Pad
	{
		SDL_Joystick* joystick = nullptr;
		es::launcher::InputBinding hotkey;
		es::launcher::InputBinding action;
	};

	bool hotkeyPressed();
	void show();
	void hide();

	Window* mWindow;
	FileData* mGame;
	std::vector<Pad> mPads;
	std::atomic<bool> mQuitRequested{ false };
	int mPressedPolls = 0;
	bool mIgnoreUntilRelease = false;
	bool mInitialized = false;
	bool mShowing = false;
	bool mUsingVolumeControl = false;
	bool mWasFullscreen = false;
	int mSavedX = 0;
	int mSavedY = 0;
	int mSavedW = 0;
	int mSavedH = 0;
};
