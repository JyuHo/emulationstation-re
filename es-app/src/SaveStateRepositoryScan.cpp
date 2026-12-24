#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace
{
	using Utils::RustText::append;
	using Utils::RustText::view;

	std::string replaceGameTokens(const std::string& pattern, const std::string& rom, const std::string& extra)
	{
		std::string name;
		es_state_name_game(view(pattern), view(rom), view(extra), &name, append);
		return name;
	}

	std::string replaceSlotTokens(const std::string& pattern, int slot)
	{
		std::string name;
		es_state_name_slot(view(pattern), slot, &name, append);
		return name;
	}
}   // namespace

void SaveStateRepository::refresh()
{
	clear();

	auto list = SaveStateConfigFile::getSaveStateConfigs(mSystem);
	for (const auto& rs : list)
	{
		std::string path = rs->getDirectory(mSystem);

		// a game can create its states directory while it runs
		Utils::FileSystem::FileSystemCache::reset(path);
		if (!Utils::FileSystem::exists(path))
			continue;

		auto files = Utils::FileSystem::getDirectoryFiles(path);
		for (const auto& file : files)
		{
			if (file.hidden || file.directory)
				continue;

			std::string rom;
			std::string romExtra;
			int slot = -1;

			std::string fileName = Utils::FileSystem::getFileName(file.path);
			if (!rs->matchSlotFile(fileName, rom, slot, &romExtra) && !rs->matchAutoFile(fileName, rom))
				continue;

			SaveState* state = new SaveState();
			state->config = rs;
			state->fileName = file.path;
			state->rom = rom;
			state->romExtra = romExtra;
			state->slot = slot;

			// Generators keep the game key and the extra part (PCSX2's CRC)
			// so copy/renumber operations keep valid file names.
			const std::string& filePattern = slot < 0 && !rs->autosave_file.empty() ? rs->autosave_file : rs->file;
			const std::string& imagePattern = slot < 0 && !rs->autosave_image.empty() ? rs->autosave_image : rs->image;

			state->fileGenerator = replaceGameTokens(filePattern, rom, romExtra);
			state->imageGenerator = replaceGameTokens(imagePattern, rom, romExtra);

			// screenshot
			if (Utils::FileSystem::exists(state->fileName + ".png"))
				state->screenshot = state->fileName + ".png";
			else if (!(slot < 0 ? rs->autosave_image : rs->image).empty())
			{
				// an empty pattern would point at the states directory itself
				const std::string& pattern = slot < 0 ? rs->autosave_image : rs->image;
				const std::string screenshot = replaceSlotTokens(
				    replaceGameTokens(Utils::FileSystem::combine(path, pattern), rom, romExtra), slot);
				if (Utils::FileSystem::exists(screenshot))
					state->screenshot = screenshot;
			}

			// retroarch specific commands
			state->racommands = rs->racommands;
			state->hasAutosave = rs->autosave;

			state->creationDate = Utils::FileSystem::getFileModificationDate(state->fileName);
			mStates[state->rom].push_back(state);
		}
	}
}
