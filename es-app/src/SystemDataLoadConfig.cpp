// System configuration loading.
//
// Parses systems.cfg, applies per-system overrides and builds the runtime
// SystemData objects. Missing optional nodes are ignored so older configs keep
// working.
#include "SystemData.h"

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

void SystemData::loadAdditionnalConfig(pugi::xml_node& srcSystems)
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

			pugi::xml_document doc;
			pugi::xml_parse_result res = doc.load_file(WINSTRINGW(customPath).c_str());
			if (!res)
			{
				LOG(LogError) << "Could not parse " << Utils::FileSystem::getFileName(customPath) << " file!";
				LOG(LogError) << res.description();
				continue;
			}

			pugi::xml_node systemList = doc.child("systemList");
			if (!systemList)
			{
				LOG(LogError) << Utils::FileSystem::getFileName(customPath) << " is missing the <systemList> tag !";
				continue;
			}

			for (pugi::xml_node system = systemList.child("system"); system; system = system.next_sibling("system"))
			{
				if (!system.child("name"))
					continue;

				std::string name = system.child("name").text().get();
				if (name.empty())
					continue;

				bool found = false;

				// Remove existing one
				for (pugi::xml_node& srcSystem : srcSystems.children())
				{
					if (std::string(srcSystem.name()) != "system")
						continue;

					std::string srcName = srcSystem.child("name").text().get();
					if (srcName != name)
						continue;

					found = true;

					for (pugi::xml_node& child : system.children())
					{
						std::string tag = child.name();
						if (tag == "name")
							continue;

						srcSystem.remove_child(tag.c_str());

						if (tag == "emulators" || !std::string(child.text().get()).empty())
							srcSystem.append_copy(child);
					}

					break;
				}

				if (!found)
					srcSystems.append_copy(system);
			}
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

	pugi::xml_document doc;

	auto buffer = Utils::FileSystem::readAllBytes(path);
	if (!buffer.size())
	{
		LOG(LogError) << "Could not open es_systems.cfg file!";
		return false;
	}

	//	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(path).c_str());
	pugi::xml_parse_result res = doc.load_buffer_inplace(buffer.data(), buffer.size(), pugi::parse_default);
	if (!res)
	{
		LOG(LogError) << "Could not parse es_systems.cfg file!";
		LOG(LogError) << res.description();
		return false;
	}

	// actually read the file
	pugi::xml_node systemList = doc.child("systemList");
	if (!systemList)
	{
		LOG(LogError) << "es_systems.cfg is missing the <systemList> tag!";
		return false;
	}

	loadAdditionnalConfig(systemList);

	// Reads the RomM settings and library snapshot (no-op unless RomM is enabled)
	Romm::RommCatalog::prepare(systemList);

	std::vector<std::string> systemsNames;

	int systemCount = 0;
	for (pugi::xml_node system = systemList.child("system"); system; system = system.next_sibling("system"))
	{
		systemsNames.push_back(system.child("fullname").text().get());
		systemCount++;
	}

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

	for (pugi::xml_node system = systemList.child("system"); system; system = system.next_sibling("system"))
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
			std::string fullname = system.child("fullname").text().get();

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
