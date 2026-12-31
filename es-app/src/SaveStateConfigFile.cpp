#include "SaveStateConfigFile.h"
#include "SystemData.h"
#include "FileData.h"
#include "utils/StringUtil.h"
#include "utils/FileSystemUtil.h"
#include "Paths.h"
#include "Log.h"
#include "es_rust.h"
#include "utils/RustText.h"
#include <mutex>

static std::mutex mLock;
static SaveStateConfigFile* mInstance;

std::string SaveStateConfig::getDirectory(SystemData* system)
{
	using Utils::RustText::view;

	std::string path;
	es_state_directory(view(directory), view(system->getName()), view(emulator), view(core), view(Paths::getSavesPath()), &path, Utils::RustText::append);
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

bool SaveStateConfig::equals(const std::shared_ptr<SaveStateConfig>& other)
{
	using Utils::RustText::view;

	const EsStateConfigKey own = { view(directory), view(emulator), view(core), view(file) };
	const EsStateConfigKey theirs = { view(other->directory), view(other->emulator), view(other->core), view(other->file) };
	return es_state_same(&own, &theirs);
}
