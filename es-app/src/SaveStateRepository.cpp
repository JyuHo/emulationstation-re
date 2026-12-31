#include "SaveStateRepository.h"

#include <vector>
#include "Paths.h"
#include "SaveStateConfigFile.h"
#include "es_rust.h"
#include "N64Identity.h"

SaveState* SaveStateRepository::_empty = new SaveState(-99);

SaveStateRepository::SaveStateRepository(SystemData* system)
{
	_newGame = nullptr;
	_autosave = nullptr;

	mSystem = system;
	N64Identity::setDatabaseDirectory(Paths::getBiosPath());
	refresh();
}

SaveStateRepository::~SaveStateRepository()
{
	clear();
}

void SaveStateRepository::clear()
{
	for (const auto& item : mStates)
		for (auto state : item.second)
			delete state;

	mStates.clear();
}

static std::vector<EsStateLayoutFlags> layoutFlags(SystemData* system)
{
	std::vector<EsStateLayoutFlags> flags;
	const auto configs = SaveStateConfigFile::getSaveStateConfigs(system);
	flags.reserve(configs.size());
	for (const auto& config : configs)
		flags.push_back({ config->autosave, config->incremental });
	return flags;
}

bool SaveStateRepository::supportsAutoSave()
{
	const auto flags = layoutFlags(mSystem);
	return es_state_layouts_support(flags.data(), flags.size(), false);
}

bool SaveStateRepository::supportsIncrementalSaveStates()
{
	const auto flags = layoutFlags(mSystem);
	return es_state_layouts_support(flags.data(), flags.size(), true);
}
