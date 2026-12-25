#include "SaveState.h"
#include "SystemData.h"
#include "FileData.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "ApiSystem.h"
#include "FileData.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"

using Utils::RustText::view;

std::string SaveState::makeStateFilename(int slot, bool fullPath, bool useImageGenerator) const
{
	const std::string& generator = useImageGenerator ? imageGenerator : fileGenerator;
	std::string ret;
	es_state_name_slot(view(generator), slot, &ret, Utils::RustText::append);

	if (fullPath)
		return Utils::FileSystem::combine(Utils::FileSystem::getParent(fileName), ret);

	return ret;
}

std::string SaveState::getScreenShot() const
{
  return screenshot;
}

std::string SaveState::setupSaveState(FileData* game, const std::string& command)
{
	if (game == nullptr)
		return command;

	bool supportsIncremental = config != nullptr ? config->incremental : game->getSourceFileData()->getSystem()->getSaveStateRepository()->supportsIncrementalSaveStates();

	// We start games with new slots : If the users saves the game, we don't loose the previous save
	int nextSlot = SaveStateRepository::getNextFreeSlot(game, this->config);

	EsStateStart start = {};
	start.file = view(fileName);
	start.slot = slot;
	start.nextSlot = nextSlot;
	start.isRetroArch = racommands;
	start.canIncrement = supportsIncremental;
	start.increments = SystemConf::getIncrementalSaveStates();
	start.usesCurrentSlot = SystemConf::getIncrementalSaveStatesUseCurrentSlot();

	// Savestate has core information ? Setup correct emulator/core
	if (slot >= -1 && this->config != nullptr && !config->isActiveConfig(game) && !racommands)
	{
		start.changesEmulator = true;
		start.emulator = view(config->emulator);
		start.core = view(config->core);
	}

	std::string cmd;
	es_state_command(view(command), &start, &cmd, Utils::RustText::append);

	bool incrementalSaveStates = start.increments && supportsIncremental;

	// RetroArch loads the state from its automatic file
	if (slot != -1 && isSlotValid() && racommands)
	{
		// Copy to state.auto file
		auto autoFilename = makeStateFilename(-1);
		if (Utils::FileSystem::exists(autoFilename))
		{
			Utils::FileSystem::removeFile(autoFilename + ".bak");
			Utils::FileSystem::renameFile(autoFilename, autoFilename + ".bak");
		}

		// Copy to state.auto.png file
		auto autoImage = autoFilename + ".png";
		if (Utils::FileSystem::exists(autoImage))
		{
			Utils::FileSystem::removeFile(autoImage + ".bak");
			Utils::FileSystem::renameFile(autoImage, autoImage + ".bak");
		}

		mAutoImageBackup = autoImage;
		mAutoFileBackup = autoFilename;

		if (!fileName.empty())
		{
			Utils::FileSystem::copyFile(fileName, autoFilename);

			if (incrementalSaveStates && nextSlot >= 0 && slot + 1 != nextSlot)
			{
				// Copy file to new slot, if the users want to reload the saved game in the slot directly from retroach
				mNewSlotFile = makeStateFilename(nextSlot);
				Utils::FileSystem::removeFile(mNewSlotFile);
				if (Utils::FileSystem::copyFile(fileName, mNewSlotFile))
					mNewSlotCheckSum = ApiSystem::getInstance()->getMD5(fileName, false);
			}
		}
	}

	return cmd;
}

void SaveState::onGameEnded(FileData* game)
{
	if (racommands)
	{
		if (slot < 0)
			return;

		if (!mNewSlotCheckSum.empty() && Utils::FileSystem::exists(mNewSlotFile))
		{
			// Check if the file in the slot has changed. If it's the same, then delete it & clear the slot
			auto fileChecksum = ApiSystem::getInstance()->getMD5(mNewSlotFile, false);
			if (fileChecksum == mNewSlotCheckSum)
				Utils::FileSystem::removeFile(mNewSlotFile);
		}

		if (!mAutoFileBackup.empty())
		{
			Utils::FileSystem::removeFile(mAutoFileBackup);
			Utils::FileSystem::renameFile(mAutoFileBackup + ".bak", mAutoFileBackup);
		}

		if (!mAutoImageBackup.empty())
		{
			Utils::FileSystem::removeFile(mAutoImageBackup);
			Utils::FileSystem::renameFile(mAutoImageBackup + ".bak", mAutoImageBackup);
		}
	}

	if (this->config != nullptr && this->config->incremental)
		SaveStateRepository::renumberSlots(game, this->config);
}

void SaveState::remove() const
{
	if (!isSlotValid())
		return;

	if (!fileName.empty())
		Utils::FileSystem::removeFile(fileName);

	if (!getScreenShot().empty())
		Utils::FileSystem::removeFile(getScreenShot());
}

bool SaveState::copyToSlot(int slot, bool move) const
{
	if (slot < 0)
		return false;

	if (!Utils::FileSystem::exists(fileName))
		return false;

	std::string destState = makeStateFilename(slot);
	std::string destStateImage = makeStateFilename(slot, true, true);
	
	if (move)
	{
		Utils::FileSystem::renameFile(fileName, destState);
		if (!getScreenShot().empty())
			Utils::FileSystem::renameFile(getScreenShot(), destStateImage);

	}
	else
	{
		Utils::FileSystem::copyFile(fileName, destState);
		if (!getScreenShot().empty())
			Utils::FileSystem::copyFile(getScreenShot(), destStateImage);
	}

	return true;
}

