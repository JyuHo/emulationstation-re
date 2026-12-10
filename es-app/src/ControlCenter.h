#pragma once

#include "ControlCenterSaveState.h"

#include <es-launcher/LaunchContext.h>

#include <atomic>
#include <functional>
#include <string>
#include <vector>

struct SDL_Joystick;
struct SaveState;
class Window;
class FileData;
class GuiControlCenter;

// The lightweight control center shown over a running game.
//
// ES keeps its window and renderer alive during a game when HideWindow is off. This watches the
// players' pads for hotkey + select, and raises that window over the game when they press it.
// The menu has volume, the game's save states, shortcuts, quit and resume. Save states are the
// one emulator-specific part: melonDS is automated with F1-F8; RetroArch/libretro, Dolphin,
// DuckStation, PCSX2 and PPSSPP expose their own Hotkey + Y chord, so the panel waits for the
// player to press it. The other emulators restart on the selected state.
// It is read through SDL with the mapping the player made in ES, like HotkeyExitWatcher, so the
// emulator does not have to release the pads.
class ControlCenter
{
  public:
	ControlCenter(Window* window, FileData* game, const std::vector<es::launcher::Controller>& controllers,
	    const std::function<void(bool)>& pauseGame, const std::function<void(bool)>& setBezelVisible = {});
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
		es::launcher::InputBinding saveState;
	};

	bool hotkeyPressed();
	bool saveStatePressed();
	void show();
	void hide();
	void restoreGameWindow();
	void buildSaveStates();
	void addMelonDSStates();
	std::string melonDSStatePath(int slot) const;
	std::vector<ControlCenterSaveState> displaySaveStates() const;
	void loadSaveState(int index);
	void deleteSaveState(int index);
	void createSaveState();
	void sendMelonDSState(int slot);
	void sendMelonDSSave(int slot);
	void captureMelonDSScreenshot(int slot);

	struct SaveEntry
	{
		ControlCenterSaveState display;
		SaveState* state = nullptr;
		std::string fileName;
		bool melonDS = false;
	};

	std::vector<SaveEntry> mSaveEntries;
	int mPendingKeySlot = 0;
	int mPendingSaveSlot = 0;

	Window* mWindow;
	FileData* mGame;
	std::function<void(bool)> mPauseGame;
	std::function<void(bool)> mSetBezelVisible;
	std::vector<Pad> mPads;
	std::atomic<bool> mQuitRequested{ false };
	int mPressedPolls = 0;
	bool mIgnoreUntilRelease = false;
	bool mInitialized = false;
	bool mShowing = false;
	bool mUsingVolumeControl = false;
	bool mWasFullscreen = false;
	unsigned long mGameWindow = 0;   // X11 window of the game, kept above the desktop panels while the panel is open
	int mSavedX = 0;
	int mSavedY = 0;
	int mSavedW = 0;
	int mSavedH = 0;
};
