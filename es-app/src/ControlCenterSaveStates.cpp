// Save-state list of the control center: the states of the current game are read from the save
// state repository, or from the melonDS slots, and shown in the panel newest first. Deleting a
// state removes its file and renumbers the remaining slots.
#include "ControlCenter.h"
#include "ControlCenterInternal.h"

#include "LocaleES.h"
#include "Log.h"
#include "Paths.h"
#include "SaveState.h"
#include "SaveStateRepository.h"
#include "FileData.h"
#include "utils/FileSystemUtil.h"

#include <algorithm>
#include <string>
#include <vector>

std::string ControlCenter::melonDSStatePath(int slot) const
{
	if (mGame == nullptr || slot < 1 || slot > 8)
		return "";

	FileData* source = mGame->getSourceFileData();
	if (source == nullptr || source->getSystem() == nullptr)
		return "";

	const std::string directory = Utils::FileSystem::combine(Paths::getSavesPath(), source->getSystem()->getName());
	const std::string stem = Utils::FileSystem::getStem(source->getPath());
	return Utils::FileSystem::combine(directory, stem + ".ml" + std::to_string(slot));
}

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

	// melonDS has no command line option for a state file. Its slots are <rom>.ml1 ... .ml8,
	// loaded with F1 ... F8 while the game runs.
	if (source->getEmulator() == "melonds")
	{
		for (int slot = 1; slot <= 8; ++slot)
		{
			const std::string path = melonDSStatePath(slot);
			if (!Utils::FileSystem::exists(path))
				continue;

			SaveEntry entry;
			entry.display.slot = slot;
			entry.display.label = _("SLOT") + " " + std::to_string(slot);
			entry.display.date = Utils::FileSystem::getFileModificationDate(path).toLocalTimeString();
			if (Utils::FileSystem::exists(path + ".png"))
				entry.display.thumbnail = path + ".png";
			entry.fileName = path;
			entry.melonDS = true;
			mSaveEntries.push_back(entry);
		}

		return;
	}

	if (!SaveStateRepository::isEnabled(source))
		return;

	SaveStateRepository* repository = source->getSystem()->getSaveStateRepository();
	repository->refresh();

	for (SaveState* state : repository->getSaveStates(source))
	{
		if (state == nullptr || !state->isSlotValid() || state->slot < -1)
			continue;

		// another emulator's states can't be loaded into the running one
		if (state->config != nullptr && !state->config->emulator.empty() && !state->config->isActiveConfig(mGame))
			continue;

		SaveEntry entry;
		entry.display.slot = state->slot;
		entry.display.label = state->slot == -1 ? _("AUTO SAVE") : _("SLOT") + " " + std::to_string(state->slot);
		entry.display.date = state->creationDate.toLocalTimeString();
		entry.display.thumbnail = state->getScreenShot();
		entry.fileName = state->fileName;
		entry.state = state;
		mSaveEntries.push_back(entry);
	}

	std::sort(mSaveEntries.begin(), mSaveEntries.end(), [](const SaveEntry& a, const SaveEntry& b)
	    { return a.state->creationDate > b.state->creationDate; });
}

std::vector<ControlCenterSaveState> ControlCenter::displaySaveStates() const
{
	std::vector<ControlCenterSaveState> result;
	result.reserve(mSaveEntries.size());
	for (const SaveEntry& entry : mSaveEntries)
		result.push_back(entry.display);

	return result;
}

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
