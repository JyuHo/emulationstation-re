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

// NOLINTNEXTLINE(performance-unnecessary-value-param)
std::vector<std::string> ApiSystem::getVideoModes(const std::string output)
{
	if (output == "")
	{
		return executeEnumerationScript("batocera-resolution listModes");
	}
	else
	{
		return executeEnumerationScript("batocera-resolution --screen " + Utils::String::shellQuote(output) + " listModes");
	}
}

std::vector<std::string> ApiSystem::getAvailableVideoOutputDevices()
{
	return executeEnumerationScript("batocera-config lsoutputs");
}

std::vector<std::string> ApiSystem::getAvailableAudioOutputDevices()
{
	return SystemServices::Audio::outputs();
}

std::string ApiSystem::getCurrentAudioOutputDevice()
{
	return SystemServices::Audio::currentOutput();
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::setAudioOutputDevice(std::string selected)
{
	bool ok = SystemServices::Audio::setOutput(selected);
	Sound::get(":/checksound.ogg")->play();
	return ok;
}

std::vector<std::string> ApiSystem::getAvailableAudioOutputProfiles()
{
	return SystemServices::Audio::profiles();
}

std::string ApiSystem::getCurrentAudioOutputProfile()
{
	return SystemServices::Audio::currentProfile();
}

// NOLINTNEXTLINE(performance-unnecessary-value-param)
bool ApiSystem::setAudioOutputProfile(std::string selected)
{
	bool ok = SystemServices::Audio::setProfile(selected);
	Sound::get(":/checksound.ogg")->play();
	return ok;
}

bool ApiSystem::getBrightness(std::vector<BrightnessDevice>& values)
{

	auto files = Utils::FileSystem::getDirContent("/sys/class/backlight");

	// sort to have a chance to keep always the same values
	files.sort();

	for (const auto& file : files)
	{
		std::string brightnessPath = file + "/brightness";
		std::string maxBrightnessPath = file + "/max_brightness";

		if (Utils::FileSystem::exists(brightnessPath) && Utils::FileSystem::exists(maxBrightnessPath))
		{
			LOG(LogInfo) << "ApiSystem::getBrightness > brightness path resolved to " << file;

			BrightnessDevice b;
			b.path = brightnessPath;
			b.pathmax = maxBrightnessPath;

			int max = Utils::String::toInteger(Utils::FileSystem::readAllText(maxBrightnessPath));
			if (max != 0)
			{
				int value = Utils::String::toInteger(Utils::FileSystem::readAllText(brightnessPath));
				// NOLINTNEXTLINE(bugprone-incorrect-roundings)
				b.value = (uint32_t)((value / (float)max * 100.0f) + 0.5f);
				values.push_back(b);
			}
		}
	}
	return values.size() > 0;
}

void ApiSystem::setBrightness(BrightnessDevice bd)
{
	if (bd.value < 1)
		bd.value = 1;

	if (bd.value > 100)
		bd.value = 100;

	int max = Utils::String::toInteger(Utils::FileSystem::readAllText(bd.pathmax));
	if (max == 0)
		return;

	float percent = (bd.value / 100.0f * (float)max) + 0.5f;

	std::string content = std::to_string((uint32_t)percent) + "\n";
	Utils::FileSystem::writeAllText(bd.path, content);
}
