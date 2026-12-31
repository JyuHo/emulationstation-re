#include "ApiKeys.h"
#include <vector>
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

std::vector<std::string> ApiSystem::getCustomRunners()
{
	return executeEnumerationScript("batocera-wine-runners");
}

std::vector<std::string> ApiSystem::getSystemInformations()
{
#if defined(_WIN32)
	return windowsSystemInformations();
#else
	return executeEnumerationScript("batocera-info --full");
#endif
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
// Shader and filter lists are resolved per emulator/core, with the built-in
// names first and the user folders after them.
std::vector<std::string> ApiSystem::getShaderList(const std::string& systemName, const std::string& emulator, const std::string& core)
{
	std::vector<std::pair<std::string, std::string>> items;
	for (const std::string& folder : { Paths::getUserShadersPath(), Paths::getShadersPath() })
	{
		if (folder.empty())
			continue;

		for (const std::string& file : Utils::FileSystem::getDirContent(folder, true))
			items.emplace_back(folder, file);
	}

	std::vector<EsApiPair> pairs;
	pairs.reserve(items.size());
	for (const auto& [folder, file] : items)
		pairs.push_back({ Utils::RustText::view(folder), Utils::RustText::view(file) });

	std::vector<std::string> ret;
	es_api_shader_list(pairs.data(), pairs.size(), &ret, Utils::RustText::addItem);
	return ret;
}

std::vector<std::string> ApiSystem::getVideoFilterList(const std::string& systemName, const std::string& emulator, const std::string& core)
{
	LOG(LogDebug) << "ApiSystem::getVideoFilterList";

	std::vector<std::string> files;
	for (const std::string& folder : { Paths::getUserVideoFilters(), Paths::getVideoFilters() })
		for (const std::string& file : Utils::FileSystem::getDirContent(folder, false))
			files.push_back(file);

	std::vector<EsText> views;
	views.reserve(files.size());
	for (const std::string& file : files)
		views.push_back(Utils::RustText::view(file));

	std::vector<std::string> ret;
	es_api_media_list({ views.data(), views.size() }, Utils::RustText::view("filt"), &ret, Utils::RustText::addItem);
	return ret;
}

std::vector<std::string> ApiSystem::getRetroachievementsSoundsList()
{
	LOG(LogDebug) << "ApiSystem::getRetroAchievementsSoundsList";

	std::vector<std::string> files;
	for (const std::string& folder : { Paths::getUserRetroachivementSounds(), Paths::getRetroachivementSounds() })
		for (const std::string& file : Utils::FileSystem::getDirContent(folder, false))
			files.push_back(file);

	std::vector<EsText> views;
	views.reserve(files.size());
	for (const std::string& file : files)
		views.push_back(Utils::RustText::view(file));

	std::vector<std::string> ret;
	es_api_media_list({ views.data(), views.size() }, Utils::RustText::view("ogg"), &ret, Utils::RustText::addItem);
	return ret;
}

// Time zone helpers read the system zoneinfo list and the current setting.
std::vector<std::string> ApiSystem::getTimezones()
{
	return SystemServices::TimeZone::list();
}

std::string ApiSystem::getCurrentTimezone()
{
	return SystemServices::TimeZone::current();
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::setTimezone(std::string tz)
{
	return SystemServices::TimeZone::set(tz);
}

std::string ApiSystem::getHostsName()
{
	const std::string hostName = SystemConf::getInstance()->get("system.hostname");
	std::string result;
	es_api_hosts_name(Utils::RustText::view(hostName), &result, Utils::RustText::append);
	return result;
}
