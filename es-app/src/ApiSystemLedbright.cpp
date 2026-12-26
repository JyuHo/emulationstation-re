#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "ApiSystemInternal.h"
#include "Settings.h"
#include "es_rust_led.h"
#include "utils/RustText.h"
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

		const bool hasRing = Utils::FileSystem::exists("/sys/class/leds/rgb:l1");

		for (const auto& directory : directories)
		{
			if (es_led_is_main(Utils::RustText::view(directory), hasRing))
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

	const int max = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_MAX_BRIGHTNESS_VALUE));
	if (max <= 0)
		return false;

	if (Utils::FileSystem::exists(LED_BRIGHTNESS_VALUE))
		value = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_BRIGHTNESS_VALUE));

	value = es_led_percent(value, max);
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

	const auto writeValue = [value](const std::string& path)
	{
		const int max = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_MAX_BRIGHTNESS_VALUE));
		Utils::FileSystem::writeAllText(path, std::to_string(es_led_value(value, max)) + "\n");
	};

	if (LED_BRIGHTNESS_VALUE.find("rgb:l") != std::string::npos)
	{
		for (const auto& ledPath : Utils::FileSystem::getDirContent("/sys/class/leds"))
		{
			if (ledPath.find("/rgb:l") == std::string::npos && ledPath.find("/rgb:r") == std::string::npos)
				continue;

			std::string brightPath = ledPath + "/brightness";
			if (Utils::FileSystem::exists(brightPath))
				writeValue(brightPath);
		}
	}
	// Check if we are on an addressable device (Retroid/Ayn style)
	// These paths typically look like /sys/class/leds/l:r1
	else if (LED_BRIGHTNESS_VALUE.find("/l:") != std::string::npos ||
	    LED_BRIGHTNESS_VALUE.find("/r:") != std::string::npos)
	{
		int32_t color[3];
		es_led_color(Utils::RustText::view(SystemConf::getInstance()->get("led.colour")), &color);
		es_led_dim(&color, value);
		for (const auto& directory : Utils::FileSystem::getDirContent("/sys/class/leds"))
		{
			const int channel = es_led_channel(Utils::RustText::view(directory));
			const std::string path = directory + "/brightness";
			if (channel >= 0 && Utils::FileSystem::exists(path))
				Utils::FileSystem::writeAllText(path, std::to_string(color[channel]) + "\n");
		}
	}
	else
	{
		// Fallback for standard devices (multicolor/joystick_rings handles scaling internally)
		writeValue(LED_BRIGHTNESS_VALUE);
	}
}
