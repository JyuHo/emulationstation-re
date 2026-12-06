// LED colour handling.
//
// Detects the LED layout exposed by the platform driver (RGB, unified or
// addressable) and reads/writes the colour values. Detection is cached in a
// static path so subsequent updates do not probe sysfs again.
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

std::string LED_COLOUR_NAME;
std::string LED_BRIGHTNESS_VALUE;
std::string LED_MAX_BRIGHTNESS_VALUE;

bool ApiSystem::getLED(int& red, int& green, int& blue)
{

	if (mSystemLedType != LED_TYPE_NONE)
		return true;

	// Anbernic RG 55G1: the stick LEDs sit behind the joypad MCU driver, not the LED class
	if (Utils::FileSystem::exists("/sys/devices/platform/singleadc-joypad/led_set"))
	{
		LED_COLOUR_NAME = "rg55g1";
		mSystemLedType = LED_TYPE_UNIFIED;
		LOG(LogInfo) << "ApiSystem::getLED > Found Anbernic RG 55G1 joystick LEDs";
	}

	auto entries = Utils::FileSystem::getDirContent("/sys/class/leds");
	bool found_addressable = false;

	for (const auto& entry : entries)
	{
		if (mSystemLedType != LED_TYPE_NONE)
			break;

		if (entry.find("joystick-left") != std::string::npos)
		{
			LED_COLOUR_NAME = "rg_vita_pro";
			mSystemLedType = LED_TYPE_UNIFIED;
			LOG(LogInfo) << "ApiSystem::getLED > Found Anbernic RG Vita Pro LED at " << entry;
			break;
		}

		if (entry.find("rgb:kbd_backlight") != std::string::npos)
		{
			LED_COLOUR_NAME = "cubexx";
			mSystemLedType = LED_TYPE_UNIFIED;
			LOG(LogInfo) << "ApiSystem::getLED > Found Anbernic CubeXX LED at " << entry;
			break;
		}

		if (entry.find("go_s:rgb:joystick_rings") != std::string::npos)
		{
			LED_COLOUR_NAME = "legiongos";
			mSystemLedType = LED_TYPE_UNIFIED;
			LOG(LogInfo) << "ApiSystem::getLED > Found Lenovo Legion Go S LED at " << entry;
			break;
		}

		if (entry.find("go:rgb:joystick_rings") != std::string::npos)
		{
			LED_COLOUR_NAME = "legiongo";
			mSystemLedType = LED_TYPE_UNIFIED;
			LOG(LogInfo) << "ApiSystem::getLED > Found Lenovo Legion Go/Go 2 LED at " << entry;
			break;
		}

		if (entry.find("multicolor") != std::string::npos ||
		    entry.find(":rgb:joystick_rings") != std::string::npos ||
		    entry.find("rgb:l1") != std::string::npos)
		{
			std::string ledColourPath = entry + "/multi_intensity";
			if (Utils::FileSystem::exists(ledColourPath))
			{
				LED_COLOUR_NAME = ledColourPath;
				mSystemLedType = LED_TYPE_UNIFIED;
				LOG(LogInfo) << "ApiSystem::getLED > Found UNIFIED LED at " << entry;
				break;
			}
		}

		// Fallback check for the Ayn Odin monochrome LEDs
		if (entry.find("left_joystick") != std::string::npos)
		{
			LED_COLOUR_NAME = "monochrome";
			mSystemLedType = LED_TYPE_UNIFIED;
			LOG(LogInfo) << "ApiSystem::getLED > Found MONOCHROME LED at " << entry;

			std::vector<std::string> mono_nodes = { "left_joystick", "right_joystick", "left_side", "right_side" };
			for (const auto& node : mono_nodes)
			{
				std::string trigger_path = "/sys/class/leds/" + node + "/trigger";
				if (Utils::FileSystem::exists(trigger_path))
				{
					Utils::FileSystem::writeAllText(trigger_path, "none\n");
				}
			}
			break;
		}

		if (entry.find("l:b1") != std::string::npos)
		{
			found_addressable = true;
		}
	}

	if (mSystemLedType == LED_TYPE_NONE && found_addressable)
	{
		mSystemLedType = LED_TYPE_ADDRESSABLE;
		LOG(LogInfo) << "ApiSystem::getLED > Found ADDRESSABLE LED type";
	}

	if (mSystemLedType == LED_TYPE_NONE)
	{
		LED_COLOUR_NAME = "notfound";
		return false;
	}

	if (mSystemLedType == LED_TYPE_UNIFIED)
	{
		if (LED_COLOUR_NAME == "monochrome")
		{
			red = 255;
			green = 255;
			blue = 255;
			executeScript("batocera-led-handheld block_color_changes");
			return true;
		}
		else if (LED_COLOUR_NAME == "cubexx" || LED_COLOUR_NAME == "rg_vita_pro" || LED_COLOUR_NAME == "legiongos" || LED_COLOUR_NAME == "legiongo" || LED_COLOUR_NAME == "rg55g1")
		{
			getLEDColours(red, green, blue);
			executeScript("batocera-led-handheld block_color_changes");
			return true;
		}
		else if (Utils::FileSystem::exists(LED_COLOUR_NAME))
		{
			std::string colourValue = Utils::FileSystem::readAllText(LED_COLOUR_NAME);
			std::stringstream ss(colourValue);
			std::string token;

			// Extract red value
			std::getline(ss, token, ' ');
			red = std::stoi(token);

			// Extract green value
			std::getline(ss, token, ' ');
			green = std::stoi(token);

			// Extract blue value
			std::getline(ss, token);
			blue = std::stoi(token);

			executeScript("batocera-led-handheld block_color_changes");   // temporarily prevent changes from external daemon
			LOG(LogInfo) << "ApiSystem::getLED > LED colours are:" << red << " " << green << " " << blue;

			return true;
		}
	}
	else if (mSystemLedType == LED_TYPE_ADDRESSABLE)
	{
		getLEDColours(red, green, blue);
		executeScript("batocera-led-handheld block_color_changes");
		return true;
	}

	return false;
}
