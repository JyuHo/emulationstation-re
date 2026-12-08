#include "SaveStateConfigFile.h"
#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Log.h"
#include <mutex>
#include <algorithm>

static std::mutex mLock;
static SaveStateConfigFile* mInstance;

static std::shared_ptr<SaveStateConfig> _default;

std::shared_ptr<SaveStateConfig> SaveStateConfig::Default()
{
	if (_default == nullptr)
	{
		_default = std::make_shared<SaveStateConfig>();
		_default->directory = "{{system}}";
		_default->file = "{{romfilename}}.state{{slot}}";
		_default->image = "{{romfilename}}.state{{slot}}.png";
		_default->nofileextension = true;
		_default->firstslot = 0;
		_default->romGroup = 1; // should be computed (but always 1)
		_default->slotGroup = 2; // should be computed (but always 2)
		_default->incremental = true;
		_default->autosave = true;
		_default->autosave_file = "{{romfilename}}.state.auto";			
		_default->autosave_image = "{{romfilename}}.state.auto.png";
		_default->racommands = true;

		_default->SetupRegEx();
	}

	return _default;
}

std::string SaveStateConfig::getDirectory(SystemData* system)
{
	std::string path = Utils::String::replace(directory, "{{system}}", system->getName());
	path = Utils::String::replace(path, "{{emulator}}", emulator);
	path = Utils::String::replace(path, "{{core}}", core.empty() ? emulator : core);

	if (!Utils::String::startsWith(path, "/"))
		path = Utils::FileSystem::combine(Paths::getSavesPath(), path);

	return path;
}

//////////////////////////////////////////////////////////////////////////////////////

SaveStateConfigFile* SaveStateConfigFile::Instance()
{
	std::unique_lock<std::mutex> lock(mLock);

	if (mInstance == nullptr)
		mInstance = new SaveStateConfigFile();

	return mInstance;
}


bool SaveStateConfigFile::isEnabled()
{
	return Instance()->mSaveStateConfigMode;
}

bool SaveStateConfig::isDefaultConfig(SystemData* system)
{
	// The default state configuration has no emulator: it applies to the
	// emulator the system normally uses.
	if (emulator.empty())
		return true;

	auto defaultEmulator = system->getDefaultEmulator();
	auto defaultCore = system->getDefaultCore();

	if (core.empty())
		return emulator == defaultEmulator;

	return emulator == defaultEmulator && core == defaultCore;
}

bool SaveStateConfig::isActiveConfig(FileData* game)
{
	if (emulator.empty())
		return true;

	auto defaultEmulator = game->getEmulator();
	auto defaultCore = game->getCore();

	if (core.empty())
		return emulator == defaultEmulator;

	return emulator == defaultEmulator && core == defaultCore;
}
