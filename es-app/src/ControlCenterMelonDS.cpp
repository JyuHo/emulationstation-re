// melonDS shortcuts of the control center: the emulator has no command line for a state file, so
// the panel writes a thumbnail next to the slot and sends Shift+F1-F8 to the focused game. Loading
// a slot sends the plain F1-F8 after the panel hid.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"

#include "Log.h"
#include "FileData.h"
#include "UinputKeyboard.h"
#include "utils/FileSystemUtil.h"

#include <SDL3/SDL.h>

#include <linux/input-event-codes.h>

#include <string>

using namespace ControlCenterDetail;

void ControlCenter::createSaveState()
{
	if (mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getEmulator() != "melonds")
		return;   // the other emulators have no portable save-state shortcut

	bool used[9] = {};
	for (const SaveEntry& entry : mSaveEntries)
		if (entry.melonDS && entry.display.slot >= 1 && entry.display.slot <= 8)
			used[entry.display.slot] = true;

	for (int slot = 1; slot <= 8; ++slot)
	{
		if (used[slot])
			continue;

		mPendingSaveSlot = slot;
		LOG(LogInfo) << "ControlCenter: saving melonDS state slot " << slot;
		return;
	}

	LOG(LogWarning) << "ControlCenter: all melonDS save-state slots are used";
}

void ControlCenter::sendMelonDSSave(int slot)
{
	if (slot < 1 || slot > 8)
		return;

	// Give the window manager time to hide the panel and focus the game again. The screenshot
	// must be taken before Shift+F1 so it shows the game at the state being saved.
	SDL_Delay(1000);

	const std::string state = melonDSStatePath(slot);
	if (!state.empty() && !captureScreen(state + ".png"))
		LOG(LogWarning) << "ControlCenter: cannot capture a thumbnail for melonDS state slot " << slot;

	UinputKeyboard keyboard;
	if (!keyboard.open())
	{
		if (!state.empty())
			Utils::FileSystem::removeFile(state + ".png");
		return;
	}

	keyboard.pressWithShift(KEY_F1 + slot - 1);
}

void ControlCenter::loadSaveState(int index)
{
	if (index < 0 || index >= static_cast<int>(mSaveEntries.size()))
		return;

	const SaveEntry& entry = mSaveEntries[index];
	if (entry.melonDS)
	{
		// the panel hides first, then sendMelonDSState() sends F1-F8 to the focused game
		mPendingKeySlot = entry.display.slot;
	}
	else if (entry.state != nullptr)
	{
		mGame->requestRestartAtState(entry.state);
		mQuitRequested = true;
	}
}

void ControlCenter::sendMelonDSState(int slot)
{
	if (slot < 1 || slot > 8)
		return;

	// give the window manager a moment to focus the game again
	SDL_Delay(250);

	UinputKeyboard keyboard;
	if (!keyboard.open())
		return;

	keyboard.press(KEY_F1 + slot - 1);
	LOG(LogInfo) << "ControlCenter: loading melonDS state slot " << slot;
}
