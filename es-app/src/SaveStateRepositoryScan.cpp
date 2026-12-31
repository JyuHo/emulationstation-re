#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "SaveStateConfigFile.h"
#include "es_rust.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <memory>
#include <utility>

namespace
{
	void readState(void* out, const EsState* state)
	{
		auto& [file, image] = *static_cast<std::pair<SaveState*, std::string>*>(out);
		file->rom = Utils::RustText::text(state->game);
		file->romExtra = Utils::RustText::text(state->extra);
		file->slot = state->slot;
		// Generators keep the game key and the extra part (PCSX2's CRC)
		// so copy/renumber operations keep valid file names.
		file->fileGenerator = Utils::RustText::text(state->filePattern);
		file->imageGenerator = Utils::RustText::text(state->imagePattern);
		image = Utils::RustText::text(state->image);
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

			auto state = std::unique_ptr<SaveState>(new SaveState());
			std::pair<SaveState*, std::string> found = { state.get(), "" };
			if (!rs->readFile(Utils::FileSystem::getFileName(file.path), &found, readState))
				continue;

			state->config = rs;
			state->fileName = file.path;

			// screenshot
			const auto existsPath = [](void*, EsText candidate) noexcept
			{ return Utils::FileSystem::exists(Utils::RustText::text(candidate)); };
			std::string screenshot;
			if (es_state_screenshot(Utils::RustText::view(state->fileName), Utils::RustText::view(path), Utils::RustText::view(found.second), nullptr, existsPath,
			        &screenshot, Utils::RustText::append))
				state->screenshot = screenshot;

			// retroarch specific commands
			state->racommands = rs->racommands;
			state->hasAutosave = rs->autosave;

			state->creationDate = Utils::FileSystem::getFileModificationDate(state->fileName);
			mStates[state->rom].push_back(state.release());
		}
	}
}
