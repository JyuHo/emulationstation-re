// Makes the system that es_systems.cfg describes, with its emulators.
#include "SystemData.h"

#include "es_rust.h"
#include "es_rust_system_files.h"
#include "FileData.h"
#include "Log.h"
#include "GamesFolder.h"
#include "Paths.h"
#include "romm/RommCatalog.h"
#include "Settings.h"
#include "SystemConfigFile.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "views/UIModeController.h"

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

	// Gives the whole path of the folder of the games. False, with an error in the log, if the system cannot be shown.
	// Without fullMode, only its description is wanted: nothing is asked of it, and no folder is made
	bool prepareSystem(const SystemMetadata& metadata, SystemEnvironmentData& environment, bool fullMode)
	{
		const std::string written = environment.mStartPath;
		const EsDescribedSystem system{ Utils::RustText::view(metadata.name), Utils::RustText::view(written), Utils::RustText::view(environment.mLaunchCommand), !environment.mSearchExtensions.empty() };
		const bool needsFolder = !UIModeController::LoadEmptySystems() && !Romm::RommCatalog::hasGamesFor(metadata.name);
		std::string& path = environment.mStartPath;
		path.clear();
		const EsGamePlaces places = GamesFolder::places();
		const EsSystemVerdict verdict = es_system_check(&system, &places, needsFolder, Settings::UseFileCache(), &path, Utils::RustText::append);
		switch (fullMode ? verdict : ES_SYSTEM_LOAD)
		{
		case ES_SYSTEM_LOAD:
			return true;
		case ES_SYSTEM_INCOMPLETE:
			LOG(LogError) << "System \"" << metadata.name << "\" is missing name, extension, or command!";
			return false;
		case ES_SYSTEM_MAKE_FOLDER:
			// A new install ships a default es_systems.cfg whose ROM folders do not
			// exist yet: create them under the home directory, or in the folder that
			// the player chose. Other paths (a mounted drive, for example) keep the
			// error, so a missing mount is not silently replaced with an empty folder.
			if (Utils::FileSystem::createDirectory(path))
			{
				LOG(LogInfo) << "Created system folder \"" << path << "\"";
				return true;
			}
			break;
		case ES_SYSTEM_NO_FOLDER:
			break;
		}
		LOG(LogError) << "System \"" << metadata.name << "\" path does not exist !";
		return false;
	}
}   // namespace

SystemData* SystemData::loadSystem(const Utils::Xml::Node& system, bool fullMode)
{
	auto [md, environment] = readDescription(system);
	if (!prepareSystem(md, environment, fullMode))
		return nullptr;

	std::vector<EmulatorData> systemEmulators = readEmulators(system);
	SystemEnvironmentData* envData = new SystemEnvironmentData(environment);
	SystemData* newSys = new SystemData(md, envData, &systemEmulators, false, false, fullMode, true);

	if (!fullMode)
		return newSys;

	if (!UIModeController::LoadEmptySystems() && newSys->getRootFolder()->getChildCount() == 0)
	{
		LOG(LogWarning) << "System \"" << md.name << "\" has no games! Ignoring it.";
		delete newSys;
		return nullptr;
	}

	if (!newSys->mIsCollectionSystem && newSys->mIsGameSystem && !md.manufacturer.empty() && !IsManufacturerSupported)
		IsManufacturerSupported = true;

	return newSys;
}
