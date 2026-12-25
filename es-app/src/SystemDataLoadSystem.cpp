#include "SystemData.h"
#include "SystemConfigFile.h"

#include "SystemConf.h"
#include "es_rust.h"
#include "romm/RommCatalog.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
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

SystemData* SystemData::loadSystem(const std::string& systemName, bool fullMode)
{
	std::string path = getConfigPath();
	if (!Utils::FileSystem::exists(path))
		return nullptr;

	Utils::Xml::Document doc;
	Utils::Xml::Node systemList = SystemConfigFile::read(doc, path);
	if (!systemList)
		return nullptr;

	loadAdditionnalConfig(systemList);

	for (const auto& system : systemList.children("system"))
	{
		std::string name = system.child("name").text();
		if (Utils::String::compareIgnoreCase(name, systemName) == 0)
			return loadSystem(system, fullMode);
	}

	return nullptr;
}

std::map<std::string, std::string> SystemData::getKnownSystemNames()
{
	std::map<std::string, std::string> ret;

	std::string path = getConfigPath();
	if (!Utils::FileSystem::exists(path))
		return ret;

	Utils::Xml::Document doc;
	Utils::Xml::Node systemList = SystemConfigFile::read(doc, path);
	if (!systemList)
		return ret;

	loadAdditionnalConfig(systemList);

	for (const auto& system : systemList.children("system"))
	{
		std::string name = system.child("name").text();
		if (name.empty())
			continue;

		std::string fullName = system.child("fullname").text();
		if (fullName.empty())
			continue;

		ret[name] = fullName;
	}

	return ret;
}

namespace
{
	std::vector<std::string> strings(EsTexts texts)
	{
		std::vector<std::string> result;
		for (size_t i = 0; i < texts.count; i++)
			result.push_back(text(texts.items[i]));
		return result;
	}

	// What es_systems.cfg says of a system
	struct SystemDescription
	{
		SystemMetadata metadata;
		SystemEnvironmentData environment;
	};

	SystemDescription readDescription(const Utils::Xml::Node& node)
	{
		SystemDescription description;
		es_system_read(node.document(), node.index(), &description, [](void* out, const EsSystem* system)
		    {
			auto& [metadata, environment] = *static_cast<SystemDescription*>(out);
			metadata = { text(system->name), text(system->fullName), text(system->theme), text(system->manufacturer), system->year, text(system->hardware) };
			environment.mStartPath = text(system->path);
			environment.mLaunchCommand = text(system->command);
			environment.mGroup = text(system->group);
			for (const std::string& extension : strings(system->extensions))
				environment.mSearchExtensions.insert(extension);
			for (size_t i = 0; i < system->platforms.count; i++)
				environment.mPlatformIds.insert(static_cast<PlatformIds::PlatformId>(system->platforms.items[i]));
			for (const std::string& platform : strings(system->unknownPlatforms))
				LOG(LogWarning) << "  Unknown platform \"" << platform << "\" for system \"" << metadata.name << "\""; });
		return description;
	}

	std::vector<EmulatorData> readEmulators(const Utils::Xml::Node& node)
	{
		std::vector<EmulatorData> emulators;
		const auto addEmulator = [](void* out, const EsSystemEmulator* emulator)
		{
			EmulatorData& data = static_cast<std::vector<EmulatorData>*>(out)->emplace_back();
			data.name = text(emulator->name);
			data.customCommandLine = text(emulator->command);
			data.incompatibleExtensions = strings(emulator->incompatibleExtensions);
			data.features = EmulatorFeatures::Features::all;
		};
		const auto addCore = [](void* out, const EsSystemCore* core)
		{
			CoreData& data = static_cast<std::vector<EmulatorData>*>(out)->back().cores.emplace_back();
			data.name = text(core->name);
			data.customCommandLine = text(core->command);
			data.incompatibleExtensions = strings(core->incompatibleExtensions);
			data.netplay = core->hasNetplay;
			data.isDefault = core->isDefault;
			data.features = EmulatorFeatures::Features::all;
		};
		es_system_emulators(node.document(), node.index(), &emulators, addEmulator, addCore);
		return emulators;
	}

	// The home folder can be written ~
	std::string expandPath(const std::string& written)
	{
		std::string path = Utils::FileSystem::getGenericPath(written);
		if (path.starts_with('~'))
			path = Utils::FileSystem::getCanonicalPath(Paths::getHomePath() + path.substr(1));
		return path;
	}
}   // namespace

SystemData* SystemData::loadSystem(const Utils::Xml::Node& system, bool fullMode)
{
	auto [md, environment] = readDescription(system);
	environment.mStartPath = expandPath(environment.mStartPath);
	const std::string& path = environment.mStartPath;

	// validate
	if (fullMode && (md.name.empty() || path.empty() || environment.mSearchExtensions.empty() || environment.mLaunchCommand.empty()))
	{
		LOG(LogError) << "System \"" << md.name << "\" is missing name, extension, or command!";
		return nullptr;
	}

	if (fullMode && !UIModeController::LoadEmptySystems() && !Utils::FileSystem::exists(path) && !Romm::RommCatalog::hasGamesFor(md.name))
	{
		// A new install ships a default es_systems.cfg whose ROM folders do not
		// exist yet: create them under the home directory. Paths outside home
		// (a mounted drive, for example) keep the error, so a missing mount is
		// not silently replaced with an empty local folder.
		if (Utils::String::startsWith(path, Paths::getHomePath() + "/") && Utils::FileSystem::createDirectory(path))
			LOG(LogInfo) << "Created system folder \"" << path << "\"";
		else
		{
			LOG(LogError) << "System \"" << md.name << "\" path does not exist !";
			return nullptr;
		}
	}

	std::vector<EmulatorData> systemEmulators = readEmulators(system);
	SystemEnvironmentData* envData = new SystemEnvironmentData(environment);
	SystemData* newSys = new SystemData(md, envData, &systemEmulators, false, false, fullMode, true);

	if (!fullMode)
		return newSys;

	if (!UIModeController::LoadEmptySystems() && newSys->getRootFolder()->getChildren().size() == 0)
	{
		LOG(LogWarning) << "System \"" << md.name << "\" has no games! Ignoring it.";
		delete newSys;
		return nullptr;
	}

	if (!newSys->mIsCollectionSystem && newSys->mIsGameSystem && !md.manufacturer.empty() && !IsManufacturerSupported)
		IsManufacturerSupported = true;

	return newSys;
}
