#include "SaveStateConfigFile.h"
#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Log.h"
#include <mutex>

static std::mutex mLock;
static SaveStateConfigFile* mInstance;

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

// The user configuration wins over the bundled one. A missing or malformed
// file leaves the built-in layouts active instead of disabling indexing.
SaveStateConfigFile::SaveStateConfigFile()
{
	std::string path = Paths::getConfigPath() + "/es_savestates.cfg";
	if (!Utils::FileSystem::exists(path))
		path = Paths::getEmulationStationPath() + "/es_savestates.cfg";
	if (!Utils::FileSystem::exists(path))
		return;

	std::string error;
	const bool isRead = mDocument.read(path, error);
	if (!isRead)
	{
		LOG(LogError) << "Could not parse es_savestates.cfg file!";
		LOG(LogError) << error;
		return;
	}

	mLayouts = mDocument.root().child("savestates");
	if (!mLayouts)
		LOG(LogError) << "es_savestates.cfg is missing the <savestates> tag!";
}

SaveStateConfigFile* SaveStateConfigFile::Instance()
{
	std::unique_lock<std::mutex> lock(mLock);

	if (mInstance == nullptr)
		mInstance = new SaveStateConfigFile();

	return mInstance;
}


bool SaveStateConfigFile::isEnabled()
{
	return static_cast<bool>(Instance()->mLayouts);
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
