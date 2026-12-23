#include "SystemData.h"
#include "SystemConfigFile.h"

#include "SystemConf.h"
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

#include <rapidjson/rapidjson.h>
#include <rapidjson/document.h>
#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

using namespace Utils;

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

#define readList(x) Utils::String::splitAny(x, " \t\r\n,", true)

SystemData* SystemData::loadSystem(const Utils::Xml::Node& system, bool fullMode)
{
	std::string path, cmd;   // , name, fullname, themeFolder;

	path = system.child("path").text();

	SystemMetadata md;
	md.name = system.child("name").text();
	md.fullName = system.child("fullname").text();
	md.manufacturer = system.child("manufacturer").text();
	md.releaseYear = Utils::String::toInteger(system.child("release").text());
	md.hardwareType = system.child("hardware").text();
	md.themeFolder = system.child("theme").text();
	if (md.themeFolder.empty())
		md.themeFolder = md.name;

	// convert extensions list from a string into a vector of strings
	std::set<std::string> extensions;
	for (const auto& ext : readList(system.child("extension").text()))
	{
		std::string extlow = Utils::String::toLower(ext);
		if (extensions.find(extlow) == extensions.cend())
			extensions.insert(extlow);
	}

	cmd = system.child("command").text();

	// platform id list
	std::string platformList = system.child("platform").text();
	std::vector<std::string> platformStrs = readList(platformList);
	std::set<PlatformIds::PlatformId> platformIds;
	for (auto it = platformStrs.cbegin(); it != platformStrs.cend(); it++)
	{
		const char* str = it->c_str();

		PlatformIds::PlatformId platformId = PlatformIds::getPlatformId(str);
		if (platformId == PlatformIds::PLATFORM_IGNORE)
		{
			// when platform is ignore, do not allow other platforms
			platformIds.clear();

			if (md.name == "imageviewer")
				platformIds.insert(PlatformIds::IMAGEVIEWER);
			else
				platformIds.insert(platformId);

			break;
		}

		// if there appears to be an actual platform ID supplied but it didn't match the list, warn
		if (platformId != PlatformIds::PLATFORM_UNKNOWN)
			platformIds.insert(platformId);
		else if (str != nullptr && str[0] != '\0' && platformId == PlatformIds::PLATFORM_UNKNOWN)
			LOG(LogWarning) << "  Unknown platform for system \"" << md.name << "\" (platform \"" << str << "\" from list \"" << platformList << "\")";
	}

	// convert path to generic directory seperators
	path = Utils::FileSystem::getGenericPath(path);

	// expand home symbol if the startpath contains ~
	if (path[0] == '~')
	{
		path.erase(0, 1);
		path.insert(0, Paths::getHomePath());
		path = Utils::FileSystem::getCanonicalPath(path);
	}

	// validate
	if (fullMode && (md.name.empty() || path.empty() || extensions.empty() || cmd.empty()))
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

	// create the system runtime environment data
	SystemEnvironmentData* envData = new SystemEnvironmentData;
	envData->mStartPath = path;
	envData->mSearchExtensions = extensions;
	envData->mLaunchCommand = cmd;
	envData->mPlatformIds = platformIds;
	envData->mGroup = system.child("group").text();

	// Emulators and cores
	std::vector<EmulatorData> systemEmulators;

	Utils::Xml::Node emulatorsNode = system.child("emulators");
	if (!emulatorsNode)
		emulatorsNode = system;

	if (emulatorsNode)
	{
		for (const auto& emuNode : emulatorsNode.children("emulator"))
		{
			EmulatorData emulatorData;
			emulatorData.name = emuNode.attribute("name");
			emulatorData.customCommandLine = emuNode.attribute("command");
			emulatorData.features = EmulatorFeatures::Features::all;

			if (!emuNode.attribute("incompatible_extensions").empty())
			{
				for (const auto& ext : readList(emuNode.attribute("incompatible_extensions")))
				{
					std::string extlow = Utils::String::toLower(ext);
					if (std::find(emulatorData.incompatibleExtensions.cbegin(), emulatorData.incompatibleExtensions.cend(), extlow) == emulatorData.incompatibleExtensions.cend())
						emulatorData.incompatibleExtensions.push_back(extlow);
				}
			}

			Utils::Xml::Node coresNode = emuNode.child("cores");
			if (!coresNode)
				coresNode = emuNode;

			if (coresNode)
			{
				for (const auto& coreNode : coresNode.children("core"))
				{
					CoreData core;
					core.name = coreNode.attribute("name");
					if (core.name.empty())
						core.name = coreNode.text();
					core.netplay = coreNode.attribute("netplay") == "true";
					core.isDefault = coreNode.attribute("default") == "true";

					if (!coreNode.attribute("incompatible_extensions").empty())
					{
						for (const auto& ext : readList(coreNode.attribute("incompatible_extensions")))
						{
							std::string extlow = Utils::String::toLower(ext);
							if (std::find(core.incompatibleExtensions.cbegin(), core.incompatibleExtensions.cend(), extlow) == core.incompatibleExtensions.cend())
								core.incompatibleExtensions.push_back(extlow);
						}
					}

					core.features = EmulatorFeatures::Features::all;
					core.customCommandLine = coreNode.attribute("command");

					emulatorData.cores.push_back(core);
				}
			}

			systemEmulators.push_back(emulatorData);
		}
	}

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
