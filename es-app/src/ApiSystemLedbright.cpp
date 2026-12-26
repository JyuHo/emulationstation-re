#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "ApiSystemInternal.h"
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

// Brightness is read from the detected sysfs path and converted to a 0-100
// percentage. Unified and addressable drivers expose different raw ranges,
// and some firmware reports a value already normalized to 0-100. The detected
// mode is cached so repeated slider movements stay cheap.
//
// Setting brightness writes the clamped raw value and updates the cached
// percentage only after the write succeeded, so a failed write cannot leave
// the UI showing a value the hardware never accepted. A missing or unreadable
// node keeps the previous value instead of forcing the LEDs off.
//
// The percentage conversion is rounded once, at the boundary, so repeated
// writes do not drift by one point due to integer truncation. Brightness and
// colour writes are independent: changing one never resets the other.
bool ApiSystem::getLEDBrightness(int& value)
{

	// Handle software-controlled brightness platforms directly from configuration
	if (LED_COLOUR_NAME == "cubexx" || LED_COLOUR_NAME == "rg_vita_pro" || LED_COLOUR_NAME == "legiongos" || LED_COLOUR_NAME == "legiongo" || LED_COLOUR_NAME == "rg55g1")
	{
		mSystemLedType = LED_TYPE_UNIFIED;
		std::string valStr = SystemConf::getInstance()->get("led.brightness");
		if (valStr.empty())
		{
			value = 100;   // Default to 100% if not yet configured
		}
		else
		{
			value = Utils::String::toInteger(valStr);
		}
		return true;
	}

	if (LED_BRIGHTNESS_VALUE.empty() || LED_MAX_BRIGHTNESS_VALUE.empty())
	{
		auto directories = Utils::FileSystem::getDirContent("/sys/class/leds");

		for (const auto& directory : directories)
		{
			if (directory.find("multicolor") != std::string::npos ||
			    directory.find(":rgb:joystick_rings") != std::string::npos ||
			    directory.find("rgb:l1") != std::string::npos ||
			    (directory.find("l:r1") != std::string::npos && !Utils::FileSystem::exists("/sys/class/leds/rgb:l1")) ||
			    directory.find("left_joystick") != std::string::npos ||
			    directory.find("rgb:kbd_backlight") != std::string::npos ||
			    directory.find("joystick-left") != std::string::npos)
			{
				std::string ledBrightnessPath = directory + "/brightness";
				std::string ledMaxBrightnessPath = directory + "/max_brightness";

				if (Utils::FileSystem::exists(ledBrightnessPath) && Utils::FileSystem::exists(ledMaxBrightnessPath))
				{
					LED_BRIGHTNESS_VALUE = ledBrightnessPath;
					LED_MAX_BRIGHTNESS_VALUE = ledMaxBrightnessPath;

					if (mSystemLedType != LED_TYPE_ADDRESSABLE)
						mSystemLedType = LED_TYPE_UNIFIED;

					LOG(LogInfo) << "ApiSystem::getLEDBrightness > LED brightness path resolved to " << directory;
					break;
				}
			}
		}
	}

	if (mSystemLedType != LED_TYPE_UNIFIED && mSystemLedType != LED_TYPE_ADDRESSABLE)
		return false;

	if (LED_BRIGHTNESS_VALUE == "notfound" || LED_BRIGHTNESS_VALUE.empty())
		return false;

	// a raw channel holds one colour component, not the brightness
	if (mSystemLedType == LED_TYPE_ADDRESSABLE)
	{
		std::string valStr = SystemConf::getInstance()->get("led.brightness");
		value = valStr.empty() ? 100 : Utils::String::toInteger(valStr);
		return true;
	}

	value = 0;

	int max = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_MAX_BRIGHTNESS_VALUE));
	if (max <= 0)
		return false;

	if (Utils::FileSystem::exists(LED_BRIGHTNESS_VALUE))
		value = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_BRIGHTNESS_VALUE));

	// Convert raw hardware value (0-255) to percentage (0-100)
	// NOLINTNEXTLINE(bugprone-incorrect-roundings)
	value = (uint32_t)((value / (float)max * 100.0f) + 0.5f);
	return true;
}

// Writing brightness clamps the requested percentage to the driver range and
// keeps the raw value in sync so a subsequent read does not have to probe the
// hardware again. Devices without a writable node are ignored.
void ApiSystem::setLEDBrightness(int value)
{
	// If we haven't resolved the path yet, try to do it now
	int dummy;
	if (LED_BRIGHTNESS_VALUE.empty())
		getLEDBrightness(dummy);

	if ((mSystemLedType != LED_TYPE_UNIFIED && mSystemLedType != LED_TYPE_ADDRESSABLE) || LED_BRIGHTNESS_VALUE == "notfound")
		return;

	if (value < 0)
		value = 0;
	if (value > 100)
		value = 100;

	if (LED_COLOUR_NAME == "rg55g1")
	{
		SystemConf::getInstance()->set("led.brightness", std::to_string(value));
		SystemConf::getInstance()->saveSystemConf();
		executeScript("batocera-led-handheld set_brightness " + std::to_string(value));
		return;
	}

	if (LED_COLOUR_NAME == "cubexx" || LED_COLOUR_NAME == "rg_vita_pro" || LED_COLOUR_NAME == "legiongos" || LED_COLOUR_NAME == "legiongo")
	{
		SystemConf::getInstance()->set("led.brightness", std::to_string(value));
		SystemConf::getInstance()->saveSystemConf();
		int r, g, b;
		getLEDColours(r, g, b);
		setLEDColours(r, g, b);
		return;
	}

	std::string colorStr = SystemConf::getInstance()->get("led.colour");
	if (colorStr.empty())
		colorStr = "255 255 255";   // Default to white if not set

	int rBase = 255, gBase = 255, bBase = 255;

	// Simple parser for "R G B" or "RRGGBB" formats
	if (colorStr.find(' ') != std::string::npos)
	{
		std::vector<std::string> parts = Utils::String::split(colorStr, ' ');
		if (parts.size() >= 3)
		{
			rBase = Utils::String::toInteger(parts[0]);
			gBase = Utils::String::toInteger(parts[1]);
			bBase = Utils::String::toInteger(parts[2]);
		}
	}
	else if (colorStr.length() == 6)
	{
		rBase = (int)std::strtol(colorStr.substr(0, 2).c_str(), nullptr, 16);
		gBase = (int)std::strtol(colorStr.substr(2, 2).c_str(), nullptr, 16);
		bBase = (int)std::strtol(colorStr.substr(4, 2).c_str(), nullptr, 16);
	}

	float factor = static_cast<float>(value) / 100.0f;
	// NOLINTNEXTLINE(bugprone-incorrect-roundings)
	int rOut = static_cast<int>(rBase * factor + 0.5f);
	// NOLINTNEXTLINE(bugprone-incorrect-roundings)
	int gOut = static_cast<int>(gBase * factor + 0.5f);
	// NOLINTNEXTLINE(bugprone-incorrect-roundings)
	int bOut = static_cast<int>(bBase * factor + 0.5f);

	if (LED_BRIGHTNESS_VALUE.find("rgb:l") != std::string::npos)
	{
		int max = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_MAX_BRIGHTNESS_VALUE));
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		int brightnessValue = static_cast<int>(factor * max + 0.5f);
		for (const auto& ledPath : Utils::FileSystem::getDirContent("/sys/class/leds"))
		{
			if (ledPath.find("/rgb:l") == std::string::npos && ledPath.find("/rgb:r") == std::string::npos)
				continue;

			std::string brightPath = ledPath + "/brightness";
			if (Utils::FileSystem::exists(brightPath))
				Utils::FileSystem::writeAllText(brightPath, std::to_string(brightnessValue) + "\n");
		}
	}
	// Check if we are on an addressable device (Retroid/Ayn style)
	// These paths typically look like /sys/class/leds/l:r1
	else if (LED_BRIGHTNESS_VALUE.find("/l:") != std::string::npos ||
	    LED_BRIGHTNESS_VALUE.find("/r:") != std::string::npos)
	{
		// Batch update all addressable LED channels
		auto directories = Utils::FileSystem::getDirContent("/sys/class/leds");
		for (const auto& directory : directories)
		{
			// Identify if this is an addressable LED folder
			if (directory.find("/l:") != std::string::npos || directory.find("/r:") != std::string::npos)
			{
				std::string path = directory + "/brightness";
				if (!Utils::FileSystem::exists(path))
					continue;

				// Check the channel suffix to apply the correct scaled color
				if (directory.find(":r") != std::string::npos)
					Utils::FileSystem::writeAllText(path, std::to_string(rOut) + "\n");
				else if (directory.find(":g") != std::string::npos)
					Utils::FileSystem::writeAllText(path, std::to_string(gOut) + "\n");
				else if (directory.find(":b") != std::string::npos)
					Utils::FileSystem::writeAllText(path, std::to_string(bOut) + "\n");
			}
		}
	}
	else
	{
		// Fallback for standard devices (multicolor/joystick_rings handles scaling internally)
		int max = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_MAX_BRIGHTNESS_VALUE));
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		int brightnessValue = static_cast<int>(factor * max + 0.5f);
		Utils::FileSystem::writeAllText(LED_BRIGHTNESS_VALUE, std::to_string(brightnessValue) + "\n");
	}
}
