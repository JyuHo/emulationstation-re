// melonDS shortcuts of the control center: the emulator has no command line for a state file, so
// the panel writes a thumbnail next to the slot and sends Shift+F1-F8 to the focused game. Loading
// a slot sends the plain F1-F8 after the panel hid.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"

#include "Log.h"
#include "FileData.h"
#include "UinputKeyboard.h"
#include "utils/FileSystemUtil.h"
#include "InputCodes.h"
#include "es_rust_control_center.h"

#include <SDL3/SDL.h>

#include <string>
#include <vector>

using namespace ControlCenterDetail;

void ControlCenter::createSaveState()
{
	if (mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getEmulator() != "melonds")
		return;   // the other emulators have no portable save-state shortcut

	std::vector<int32_t> used;
	for (const SaveEntry& entry : mSaveEntries)
		if (entry.melonDS)
			used.push_back(entry.display.slot);

	mPendingSaveSlot = es_melonds_free_slot(used.data(), used.size());
	if (mPendingSaveSlot > 0)
		LOG(LogInfo) << "ControlCenter: saving melonDS state slot " << mPendingSaveSlot;
	else
		LOG(LogWarning) << "ControlCenter: all melonDS save-state slots are used";
}

void ControlCenter::sendMelonDSSave(int slot)
{
	if (!es_control_center_melonds_slot_valid(slot))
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
	if (!es_control_center_melonds_slot_valid(slot))
		return;

	// give the window manager a moment to focus the game again
	SDL_Delay(250);

	UinputKeyboard keyboard;
	if (!keyboard.open())
		return;

	keyboard.press(KEY_F1 + slot - 1);
	LOG(LogInfo) << "ControlCenter: loading melonDS state slot " << slot;
}
