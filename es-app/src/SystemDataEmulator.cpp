#include "SystemData.h"

#include "EmulatorChoices.h"
#include "SystemConf.h"
#include "es_rust.h"
#include "romm/RommCatalog.h"
#include "utils/FileSystemUtil.h"
#include "utils/ThreadPool.h"
#include "CollectionSystemManager.h"
#include "FileFilterIndex.h"
#include "FileSorts.h"
#include "Gamelist.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Settings.h"
#include "ThemeData.h"
#include "views/UIModeController.h"
#include <fstream>
#include "Window.h"
#include "LocaleES.h"
#include "utils/StringUtil.h"
#include "utils/Randomizer.h"
#include "views/ViewController.h"
#include "ThreadedHasher.h"
#include <unordered_set>
#include <algorithm>
#include <functional>
#include "SaveStateRepository.h"
#include "Paths.h"
#include "SystemRandomPlaylist.h"
#include "ThemeData.h"

using namespace Utils;
using Utils::RustText::text;
using Utils::RustText::view;

std::string SystemData::getEmulator(bool resolveDefault)
{
	const EmulatorChoices choices(mEmulators);
	const std::string emulator = SystemConf::getInstance()->get(getName() + ".emulator");
	return text(es_system_emulator(choices.get(), view(emulator), resolveDefault));
}

std::string SystemData::getCore(bool resolveDefault)
{
	const EmulatorChoices choices(mEmulators);
	const std::string emulator = SystemConf::getInstance()->get(getName() + ".emulator");
	const std::string core = SystemConf::getInstance()->get(getName() + ".core");
	return text(es_system_core(choices.get(), view(emulator), view(core), resolveDefault));
}

std::string SystemData::getDefaultEmulator()
{
	const EmulatorChoices choices(mEmulators);
	return text(es_default_emulator(choices.get()));
}

std::string SystemData::getDefaultCore(const std::string& emulatorName)
{
	const EmulatorChoices choices(mEmulators);
	return text(es_default_core(choices.get(), view(emulatorName)));
}

std::string SystemData::getLaunchCommand(const std::string& emulatorName, const std::string& coreName)
{
	const EmulatorChoices choices(mEmulators);
	const std::string command = text(es_emulator_command(choices.get(), view(emulatorName), view(coreName)));
	return command.empty() ? getSystemEnvData()->mLaunchCommand : command;
}

std::vector<std::string> SystemData::getCoreNames(const std::string& emulatorName)
{
	std::vector<std::string> list;

	for (auto& emulator : mEmulators)
		if (emulatorName == emulator.name)
			for (auto& core : emulator.cores)
				list.push_back(core.name);

	return list;
}

bool SystemData::hasEmulatorSelection()
{
	if (isCollection() || hasPlatformId(PlatformIds::PLATFORM_IGNORE))
		return false;

	int ec = 0;
	int cc = 0;

	for (auto& emulator : mEmulators)
	{
		ec++;
		cc += (int)emulator.cores.size();
	}

	return ec > 1 || cc > 1;
}

std::string SystemData::getKeyboardMappingFilePath()
{
	return Paths::getUserKeyboardMappingsPath() + "/" + getName() + ".keys";
}

bool SystemData::hasKeyboardMapping()
{
	if (isCollection())
		return false;

	return Utils::FileSystem::exists(getKeyboardMappingFilePath());
}

KeyMappingFile SystemData::getKeyboardMapping()
{
	KeyMappingFile ret;

	if (Utils::FileSystem::exists(getKeyboardMappingFilePath()))
		ret = KeyMappingFile::load(getKeyboardMappingFilePath());
	else
	{
		std::string path = Paths::getKeyboardMappingsPath();
		if (!path.empty())
			ret = KeyMappingFile::load(path + "/" + getName() + ".keys");
	}

	ret.path = getKeyboardMappingFilePath();
	return ret;
}

bool SystemData::shouldExtractHashesFromArchives()
{
	return !hasPlatformId(PlatformIds::ARCADE) &&
	    !hasPlatformId(PlatformIds::NEOGEO) &&
	    !hasPlatformId(PlatformIds::DAPHNE) &&
	    !hasPlatformId(PlatformIds::LUTRO) &&
	    !hasPlatformId(PlatformIds::SEGA_DREAMCAST) &&
	    !hasPlatformId(PlatformIds::ATOMISWAVE) &&
	    !hasPlatformId(PlatformIds::NAOMI);
}
