#include "SaveStateRepository.h"
#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"
#include <regex>
#include "Log.h"

#include <time.h>
#include "Paths.h"
#include "utils/VectorEx.h"
#include "SaveStateConfigFile.h"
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

bool SaveStateRepository::supportsAutoSave()
{
	for (const auto& rs : SaveStateConfigFile::getSaveStateConfigs(mSystem))
		if (rs->autosave)
			return true;

	return false;
}

bool SaveStateRepository::supportsIncrementalSaveStates()
{
	for (const auto& rs : SaveStateConfigFile::getSaveStateConfigs(mSystem))
		if (rs->incremental)
			return true;

	return false;
}
