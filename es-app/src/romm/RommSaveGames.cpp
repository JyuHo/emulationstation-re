#include "romm/RommSaveGames.h"

#include "FileData.h"
#include "Paths.h"
#include "SaveStateConfigFile.h"
#include "SaveStateRepository.h"
#include "SystemData.h"
#include "Window.h"
#include "romm/RommCatalog.h"
#include "romm/RommHostLibrary.h"
#include "romm/RommSync.h"
#include "utils/RustText.h"

#include <string>
#include <vector>

using Utils::RustText::view;

static EsStateLayout layoutOf(const SaveStateConfig& config)
{
	return { view(config.emulator), view(config.core), view(config.gameKey), view(config.directory), view(config.file), view(config.image),
		view(config.autosave_file), view(config.autosave_image), config.romGroup, config.slotGroup, config.extraGroup, config.firstslot,
		config.nofileextension, config.autosave, config.incremental, config.racommands };
}

void Romm::withSaveGame(FileData* game, const std::function<void(const EsRommSaveGame&)>& use)
{
	FileData* source = game != nullptr && game->getType() == GAME ? game->getSourceFileData() : nullptr;
	if (source == nullptr || source->isRemote() || source->getSystem() == nullptr)
		return;

	const std::string path = source->getPath();
	const int number = RommCatalog::getRomId(path);
	if (number <= 0)
		return;

	const std::string name = source->getName();
	const std::string system = source->getSystem()->getName();
	const std::string emulator = source->getEmulator();
	const std::string core = source->getCore();
	const auto configs = SaveStateConfigFile::getSaveStateConfigs(source->getSystem());
	std::vector<EsStateLayout> layouts;
	layouts.reserve(configs.size());
	for (const auto& config : configs)
		layouts.push_back(layoutOf(*config));

	use({ number, view(path), view(name), view(system), view(emulator), view(core), layouts.data(), layouts.size() });
}

void Romm::savesFolder(void* out, EsAppend append) noexcept
{
	RommHostLibrary::give(Paths::getSavesPath(), out, append);
}

void Romm::gamesWithSaves(void* out, void (*give)(void* out, const EsRommSaveGame* game)) noexcept
{
	for (SystemData* system : SystemData::sSystemVector)
	{
		if (system == nullptr || !system->isGameSystem() || system->isCollection() || system->getRootFolder() == nullptr)
			continue;

		for (FileData* game : system->getRootFolder()->getFilesRecursive(GAME))
			withSaveGame(game, [out, give](const EsRommSaveGame& data)
			    { give(out, &data); });
	}
}

// The thread of the pages uses the lists of the states
void Romm::refreshSaveStates() noexcept
{
	Window* window = RommSync::getWindow();
	if (window == nullptr)
		return;

	window->postToUiThread([]
	    {
		for (SystemData* system : SystemData::sSystemVector)
			if (system != nullptr && system->getSaveStateRepository() != nullptr)
				system->getSaveStateRepository()->refresh(); });
}
