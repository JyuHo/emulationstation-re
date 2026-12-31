// Core system API.
//
// Provides the singleton, version/application information, free-space probes
// and a few global helpers used by the settings and information screens. The
// platform-specific feature groups live in the companion ApiSystem*.cpp files.
//
// Free-space values are reported in human-readable units and never throw: a
// missing mount point simply returns an empty string.
#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "Settings.h"
#include "Log.h"
#include "HttpReq.h"
#include "AudioManager.h"
#include "VolumeControl.h"
#include "InputManager.h"
#include "EmulationStation.h"
#include "SystemConf.h"
#include "Sound.h"
#include "utils/Platform.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "utils/ThreadPool.h"
#include "RetroAchievements.h"
#include "utils/ZipFile.h"
#include "Paths.h"
#include "utils/VectorEx.h"
#include "LocaleES.h"
#include "es_rust.h"
#include "utils/RustText.h"
#if defined(_WIN32)
#include "windows/ApiSystemWindows.h"
#endif

#include <stdlib.h>
#include <sstream>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <fstream>
#include <SDL3/SDL.h>

/*
#include "ApiSystemScripts.h"
*/

ApiSystem::ApiSystem() {}

ApiSystem::LED_TYPE ApiSystem::mSystemLedType = ApiSystem::LED_TYPE_NONE;

ApiSystem* ApiSystem::getInstance()
{
	static ApiSystem* instance = []
	{
		auto* api = new ApiSystem();
		IExternalActivity::Instance = api;
		return api;
	}();

	return instance;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
unsigned long ApiSystem::getFreeSpaceGB(std::string mountpoint)
{
	LOG(LogDebug) << "ApiSystem::getFreeSpaceGB";

	std::error_code error;
	const std::filesystem::space_info space = std::filesystem::space(mountpoint, error);
	return error ? 0 : space.free / (1024 * 1024 * 1024);
}

std::string ApiSystem::getFreeSpaceInfo(const std::string mountpoint)
{
	LOG(LogDebug) << "ApiSystem::getFreeSpaceInfo";

	std::error_code error;
	const std::filesystem::space_info space = std::filesystem::space(mountpoint, error);
	if (error)
		return "";

	const unsigned long long total = space.capacity;
	const unsigned long long free = space.free;
	const unsigned long long used = total - free;
	std::string text;
	es_api_free_space_info(used, total, &text, Utils::RustText::append);
	return text;
}

bool ApiSystem::isAlmostFull(const std::string& mountpoint)
{
	return getFreeSpaceGB(mountpoint) < 2;
}

std::string ApiSystem::getVersion(bool extra)
{
	LOG(LogDebug) << "ApiSystem::getVersion";

	if (isScriptingSupported(VERSIONINFO))
	{
		std::string command = "batocera-version";
		if (extra)
			command += " --extra";

		auto res = executeEnumerationScript(command);
		if (res.size() > 0 && !res[0].empty())
			return res[0];
	}

	if (extra)
		return "none";

	std::string localVersionFile = Paths::getVersionInfoPath();
	if (!Utils::FileSystem::exists(localVersionFile))
		localVersionFile = Paths::findEmulationStationFile("version.info");

	if (Utils::FileSystem::exists(localVersionFile))
	{
		const std::string localVersion = Utils::FileSystem::readAllText(localVersionFile);
		std::string version;
		es_api_version_text(Utils::RustText::view(localVersion), &version, Utils::RustText::append);
		return version;
	}

	return PROGRAM_VERSION_STRING;
}

std::string ApiSystem::getApplicationName()
{
	std::string localVersionFile = Paths::findEmulationStationFile("about.info");
	if (Utils::FileSystem::exists(localVersionFile))
	{
		const std::string aboutInfo = Utils::FileSystem::readAllText(localVersionFile);
		const std::string version = ApiSystem::getInstance()->getVersion();
		std::string name;
		es_application_name(Utils::RustText::view(aboutInfo), Utils::RustText::view(version), &name, Utils::RustText::append);
		return name;
	}

	return "EMULATIONSTATION";
}

// BusyComponent* ui
bool ApiSystem::ping()
{
#if defined(_WIN32)
	return windowsPing();
#else
	// Google DNS
	if (!executeScript("ping -c 1 -W 2 -t 255 8.8.8.8"))
	{
		// Cloudflare DNS
		if (!executeScript("ping -c 1 -W 2 -t 255 1.1.1.1"))
		{
			// Quad9 DNS
			return executeScript("ping -c 1 -W 2 -t 255 9.9.9.9");
		}
	}

	return true;
#endif
}
