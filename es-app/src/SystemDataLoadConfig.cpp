// System configuration loading.
//
// Parses systems.cfg, applies per-system overrides and builds the runtime
// SystemData objects. Missing optional nodes are ignored so older configs keep
// working.
#include "SystemData.h"
#include "SystemConfigFile.h"
#include "SystemConfigMerge.h"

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

void SystemData::loadAdditionnalConfig(Utils::Xml::Node& srcSystems)
{
	std::vector<std::string> rootPaths = { Paths::getConfigPath(), Paths::getEmulationStationPath() };
	rootPaths.insert(rootPaths.end(), Paths::getSystemConfigPaths().cbegin(), Paths::getSystemConfigPaths().cend());
	rootPaths.insert(rootPaths.end(), Paths::getSystemDataPaths().cbegin(), Paths::getSystemDataPaths().cend());
	for (const auto& rootPath : VectorHelper::distinct(rootPaths, [](auto x)
	         { return x; }))
	{
		for (const auto& customPath : Utils::FileSystem::getDirContent(rootPath, false, false))
		{
			if (Utils::FileSystem::getExtension(customPath) != ".cfg")
				continue;

			if (!Utils::String::startsWith(Utils::FileSystem::getFileName(customPath), "es_systems_"))
				continue;

			Utils::Xml::Document doc;
			SystemConfigFile::merge(srcSystems, SystemConfigFile::read(doc, customPath));
		}
	}
}

// creates systems from information located in a config file
bool SystemData::loadConfig(Window* window)
{
	deleteSystems();
	ThemeData::setDefaultTheme(nullptr);
	UIModeController::getInstance();   // Init UIModeController before loading systems

	std::string path = getConfigPath();

	LOG(LogInfo) << "Loading system config file " << path << "...";

	if (!Utils::FileSystem::exists(path))
	{
		LOG(LogError) << "es_systems.cfg file does not exist!";
		return false;
	}

	Utils::Xml::Document doc;
	Utils::Xml::Node systemList = SystemConfigFile::read(doc, path);
	if (!systemList)
		return false;

	loadAdditionnalConfig(systemList);

	// Reads the RomM settings and library snapshot (no-op unless RomM is enabled)
	Romm::RommCatalog::prepare(systemList);

	const std::vector<Utils::Xml::Node> systemNodes = systemList.children("system");
	const int systemCount = static_cast<int>(systemNodes.size());

	std::vector<std::string> systemsNames;
	systemsNames.reserve(systemNodes.size());
	for (const auto& system : systemNodes)
		systemsNames.push_back(system.child("fullname").text());

	if (systemCount == 0)
	{
		LOG(LogError) << "no system found in es_systems.cfg";
		return false;
	}

	CustomFeatures::loadEsFeaturesFile();

	int currentSystem = 0;

	typedef SystemData* SystemDataPtr;

	ThreadPool* pThreadPool = nullptr;
	SystemDataPtr* systems = nullptr;

	// Allow threaded loading only if processor threads > 1 so it does not apply on machines like Pi0.
	if (std::thread::hardware_concurrency() > 1 && Settings::ThreadedLoading())
	{
		pThreadPool = new ThreadPool("loadConfig");

		systems = new SystemDataPtr[systemCount];
		for (int i = 0; i < systemCount; i++)
			systems[i] = nullptr;

		pThreadPool->queueWorkItem([]
		    { CollectionSystemManager::get()->loadCollectionSystems(); });
	}

	int processedSystem = 0;

	for (const auto& system : systemNodes)
	{
		if (pThreadPool != nullptr)
		{
			pThreadPool->queueWorkItem([system, currentSystem, systems, &processedSystem]
			    {
				systems[currentSystem] = loadSystem(system);
				processedSystem++; });
		}
		else
		{
			std::string fullname = system.child("fullname").text();

			if (window != nullptr)
				window->renderSplashScreen(fullname, systemCount == 0 ? 0 : (float)currentSystem / (float)(systemCount + 2));

			SystemData* pSystem = loadSystem(system);
			if (pSystem != nullptr)
				sSystemVector.push_back(pSystem);
		}

		currentSystem++;
	}

	if (pThreadPool != nullptr)
	{
		if (window != nullptr)
		{
			pThreadPool->wait([window, &processedSystem, systemCount, &systemsNames]
			    {
				int px = processedSystem - 1;
				if (px >= 0 && px < (int)systemsNames.size())
					window->renderSplashScreen(systemsNames.at(px), (float)px / (float)(systemCount + 2)); }, 50);
		}
		else
			pThreadPool->wait();

		for (int i = 0; i < systemCount; i++)
		{
			SystemData* pSystem = systems[i];
			if (pSystem != nullptr)
				sSystemVector.push_back(pSystem);
		}

		delete[] systems;
		delete pThreadPool;

		if (window != nullptr)
			window->renderSplashScreen(_("Collections"), systemCount == 0 ? 0 : currentSystem / (float)(systemCount + 1));
	}
	else
	{
		if (window != nullptr)
			window->renderSplashScreen(_("Collections"), systemCount == 0 ? 0 : currentSystem / (float)(systemCount + 1));

		CollectionSystemManager::get()->loadCollectionSystems();
	}

	if (SystemData::sSystemVector.size() > 0)
	{
		createGroupedSystems();

		// Load features before creating collections
		// loadFeatures();

		CollectionSystemManager::get()->updateSystemsList();

		for (const auto& sys : SystemData::sSystemVector)
		{
			auto theme = sys->getTheme();
			if (theme != nullptr)
			{
				ViewController::get()->onThemeChanged(theme);
				break;
			}
		}
	}

	if (window != nullptr && !ThreadedHasher::isRunning())
	{
		int checkIndex = 0;

		if (Settings::CheevosCheckIndexesAtStart())
			checkIndex |= (int)ThreadedHasher::HASH_CHEEVOS_MD5;   // NOLINT(bugprone-signed-bitwise): flag mask

		if (SystemConf::getInstance()->getBool("global.netplay") && Settings::NetPlayCheckIndexesAtStart())
			checkIndex |= (int)ThreadedHasher::HASH_NETPLAY_CRC;   // NOLINT(bugprone-signed-bitwise): flag mask

		if (checkIndex != 0)
			ThreadedHasher::start(window, (ThreadedHasher::HasherType)checkIndex, false, true);
	}

	ThemeFileCache::getInstance().clear();

	return true;
}
