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

std::vector<std::string> ApiSystem::getAvailableAudioOutputDevices()
{
	return SystemServices::Audio::outputs();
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
				b.value = static_cast<uint32_t>(es_brightness_percent(value, max));
				values.push_back(b);
			}
		}
	}
	return values.size() > 0;
}

void ApiSystem::setBrightness(BrightnessDevice bd)
{
	const int max = Utils::String::toInteger(Utils::FileSystem::readAllText(bd.pathmax));
	std::string content;
	if (!es_brightness_value(bd.value, max, &content, Utils::RustText::append))
		return;

	Utils::FileSystem::writeAllText(bd.path, content);
}
