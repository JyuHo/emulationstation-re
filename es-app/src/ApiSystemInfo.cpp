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

#include <stdlib.h>
#include <sstream>
#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <algorithm>
#include <fstream>
#include <SDL3/SDL.h>
#include <pugixml/src/pugixml.hpp>
#include <rapidjson/rapidjson.h>
#include <rapidjson/pointer.h>

#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <arpa/inet.h>

/*
#include "ApiSystemScripts.h"
*/

std::vector<std::string> ApiSystem::getCustomRunners()
{
	return executeEnumerationScript("batocera-wine-runners");
}

std::vector<std::pair<std::string, std::string>> ApiSystem::getSystemInformations()
{
	std::vector<std::pair<std::string, std::string>> rows;
	for (const auto& line : executeEnumerationScript("batocera-info --full"))
	{
		const auto separator = line.find(':');
		if (separator == std::string::npos)
			continue;

		const std::string value = line.substr(separator + 1);
		const bool isAddresses = Utils::String::startsWith(line, "NETWORK IP ADDRESS");   // they are apart
		rows.emplace_back(line.substr(0, separator), isAddresses ? Utils::String::replace(value, ":", " ") : value);
	}
	return rows;
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
// Shader and filter lists are resolved per emulator/core, with the built-in
// names first and the user folders after them.
std::vector<std::string> ApiSystem::getShaderList(const std::string& systemName, const std::string& emulator, const std::string& core)
{
	std::vector<std::string> ret;

	for (const auto& folder : { Paths::getUserShadersPath(), Paths::getShadersPath() })
	{
		if (folder.empty())
			continue;

		for (const auto& file : Utils::FileSystem::getDirContent(folder, true))
		{
			auto extension = Utils::FileSystem::getExtension(file);
			if (extension != ".slangp" && extension != ".glslp")
				continue;

			auto name = Utils::FileSystem::createRelativePath(file, folder, false);
			if (Utils::String::startsWith(name, "./"))
				name = name.substr(2);
			name = name.substr(0, name.size() - extension.size());

			if (std::find(ret.cbegin(), ret.cend(), name) == ret.cend())
				ret.push_back(name);
		}
	}

	std::sort(ret.begin(), ret.end());
	return ret;
}

std::vector<std::string> ApiSystem::getVideoFilterList(const std::string& systemName, const std::string& emulator, const std::string& core)
{
	std::vector<std::string> ret;

	LOG(LogDebug) << "ApiSystem::getVideoFilterList";

	for (const auto& folder : { Paths::getUserVideoFilters(), Paths::getVideoFilters() })
	{
		for (const auto& file : Utils::FileSystem::getDirContent(folder, false))
		{
			auto videofilter = Utils::FileSystem::getFileName(file);
			if (videofilter.substr(videofilter.find_last_of('.') + 1) == "filt")
			{
				if (std::find(ret.cbegin(), ret.cend(), videofilter) == ret.cend())
					ret.push_back(videofilter.substr(0, videofilter.find_last_of('.')));
			}
		}
	}

	std::sort(ret.begin(), ret.end());
	return ret;
}

std::vector<std::string> ApiSystem::getRetroachievementsSoundsList()
{
	std::vector<std::string> ret;

	LOG(LogDebug) << "ApiSystem::getRetroAchievementsSoundsList";

	for (const auto& folder : { Paths::getUserRetroachivementSounds(), Paths::getRetroachivementSounds() })
	{
		for (const auto& file : Utils::FileSystem::getDirContent(folder, false))
		{
			auto sound = Utils::FileSystem::getFileName(file);
			if (sound.substr(sound.find_last_of('.') + 1) == "ogg")
			{
				if (std::find(ret.cbegin(), ret.cend(), sound) == ret.cend())
					ret.push_back(sound.substr(0, sound.find_last_of('.')));
			}
		}
	}

	std::sort(ret.begin(), ret.end());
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

std::string ApiSystem::getRunningArchitecture()
{
	auto res = executeEnumerationScript("uname -m");
	if (res.size() > 0)
		return res[0];

	return "";
}

std::string ApiSystem::getRunningBoard()
{
	auto res = executeEnumerationScript("cat /boot/boot/batocera.board");
	if (res.size() > 0)
		return res[0];

	return "";
}

std::string ApiSystem::getHostsName()
{
	auto hostName = SystemConf::getInstance()->get("system.hostname");
	if (!hostName.empty())
		return hostName;

	return "127.0.0.1";
}
