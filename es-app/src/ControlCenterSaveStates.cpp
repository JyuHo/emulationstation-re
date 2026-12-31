// Save-state list of the control center: the states of the current game are read from the save
// state repository and shown in the panel newest first (the melonDS slots are listed in
// ControlCenterMelonDS.cpp). Deleting a state removes its file and renumbers the remaining slots.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"

#include "LocaleES.h"
#include "Log.h"
#include "SaveState.h"
#include "SaveStateRepository.h"
#include "FileData.h"
#include "es_rust_control_center.h"
#include "utils/RustText.h"
#include "utils/FileSystemUtil.h"

#include <algorithm>
#include <string>
#include <vector>

// Lists the states of the running game for the panel. melonDS keeps its own slot files; every
// other emulator goes through the save state repository of the game's system.
void ControlCenter::buildSaveStates()
{
	mSaveEntries.clear();

	// states created while the game runs must be visible even if a previous listing cached the
	// directory without them
	Utils::FileSystem::FileSystemCache::reset();

	if (mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return;

	if (source->getEmulator() == "melonds")
	{
		addMelonDSStates();
		return;
	}

	if (!SaveStateRepository::isEnabled(source))
		return;

	// The repository may have been filled before the game started: read the folder again
	SaveStateRepository* repository = source->getSystem()->getSaveStateRepository();
	repository->refresh();

	for (SaveState* state : repository->getSaveStates(source))
	{
		// -1 is the auto save; lower values are not states the panel can load
		const bool hasConfig = state != nullptr && state->config != nullptr && !state->config->emulator.empty();
		const bool configActive = hasConfig && state->config->isActiveConfig(mGame);
		if (state == nullptr ||
		    !es_control_center_state_listed(state->slot, state->isSlotValid(),
		        hasConfig ? Utils::RustText::view(state->config->emulator) : EsText{}, configActive))
			continue;

		SaveEntry entry;
		entry.display.slot = state->slot;
		entry.display.label = es_control_center_is_auto_slot(state->slot) ? _("AUTO SAVE") : _("SLOT") + " " + std::to_string(state->slot);
		entry.display.date = state->creationDate.toLocalTimeString();
		entry.display.thumbnail = state->getScreenShot();
		entry.fileName = state->fileName;
		entry.state = state;
		mSaveEntries.push_back(entry);
	}

	// newest first, as the emulators list them
	std::sort(mSaveEntries.begin(), mSaveEntries.end(), [](const SaveEntry& a, const SaveEntry& b)
	    { return a.state->creationDate > b.state->creationDate; });
}

// What the panel draws: the display part of each entry, in the same order as mSaveEntries
std::vector<ControlCenterSaveState> ControlCenter::displaySaveStates() const
{
	std::vector<ControlCenterSaveState> result;
	result.reserve(mSaveEntries.size());
	for (const SaveEntry& entry : mSaveEntries)
		result.push_back(entry.display);

	return result;
}

// Deletes the state at this row of the panel, then lists the states again so the rows and the
// slot numbers match the files left on disk.
void ControlCenter::deleteSaveState(int index)
{
	LOG(LogInfo) << "ControlCenter: deleting save state " << index;
	if (index < 0 || index >= static_cast<int>(mSaveEntries.size()) || mGame == nullptr)
		return;

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return;

	const SaveEntry entry = mSaveEntries[index];
	if (entry.melonDS)
	{
		const bool removed = Utils::FileSystem::removeFile(entry.fileName);
		LOG(LogInfo) << "ControlCenter: removed " << entry.fileName << " (" << removed << ")";
		// remove the sidecar thumbnails older versions created next to the state
		Utils::FileSystem::removeFile(entry.fileName + ".png");
	}
	else if (entry.state != nullptr)
	{
		const std::shared_ptr<SaveStateConfig> config = entry.state->config;
		entry.state->remove();

		SaveStateRepository* repository = source->getSystem()->getSaveStateRepository();
		if (config != nullptr)
			SaveStateRepository::renumberSlots(source, config);
		repository->refresh();
	}

	buildSaveStates();
}
