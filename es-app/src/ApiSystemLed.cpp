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
#include "LedColor.h"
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
#include "utils/RustText.h"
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
#include <algorithm>
#include <vector>
#include <fstream>
#include <SDL3/SDL.h>

/*
#include "ApiSystemScripts.h"
*/

std::string LED_COLOUR_NAME;
std::string LED_BRIGHTNESS_VALUE;
std::string LED_MAX_BRIGHTNESS_VALUE;

namespace
{
	bool ledExists(void* /*context*/, EsText path) noexcept
	{
		return Utils::FileSystem::exists(Utils::RustText::text(path));
	}

	void writeMonoTrigger()
	{
		std::vector<std::string> triggers;
		es_led_mono_node_paths(Utils::RustText::view("trigger"), &triggers, Utils::RustText::addItem);
		for (const auto& path : triggers)
			if (Utils::FileSystem::exists(path))
				Utils::FileSystem::writeAllText(path, "none\n");
	}
}   // namespace

bool ApiSystem::getLED(int& red, int& green, int& blue)
{
	using Utils::RustText::view;

	if (mSystemLedType != LED_TYPE_NONE)
		return true;

	// Anbernic RG 55G1: the stick LEDs sit behind the joypad MCU driver, not the LED class
	std::string specialName;
	if (es_led_special(Utils::FileSystem::exists("/sys/devices/platform/singleadc-joypad/led_set"), &specialName, Utils::RustText::append))
	{
		LED_COLOUR_NAME = specialName;
		mSystemLedType = LED_TYPE_UNIFIED;
		LOG(LogInfo) << "ApiSystem::getLED > Found Anbernic RG 55G1 joystick LEDs";
	}

	auto entries = Utils::FileSystem::getDirContent("/sys/class/leds");
	bool found_addressable = false;

	for (const auto& entry : entries)
	{
		if (mSystemLedType != LED_TYPE_NONE)
			break;

		const EsLight light = es_led_light(view(entry));
		std::string name;
		const EsLedScan scan = es_led_scan(static_cast<uint8_t>(light), view(entry), nullptr, ledExists, &name, Utils::RustText::append);
		if (scan == ES_LED_SCAN_OTHER)
			continue;
		if (scan == ES_LED_SCAN_ADDRESSABLE)
		{
			found_addressable = true;
			continue;
		}

		LED_COLOUR_NAME = name;
		mSystemLedType = LED_TYPE_UNIFIED;
		if (scan == ES_LED_SCAN_RG_VITA_PRO)
			LOG(LogInfo) << "ApiSystem::getLED > Found Anbernic RG Vita Pro LED at " << entry;
		else if (scan == ES_LED_SCAN_CUBEXX)
			LOG(LogInfo) << "ApiSystem::getLED > Found Anbernic CubeXX LED at " << entry;
		else if (scan == ES_LED_SCAN_LEGION_GO_S)
			LOG(LogInfo) << "ApiSystem::getLED > Found Lenovo Legion Go S LED at " << entry;
		else if (scan == ES_LED_SCAN_LEGION_GO)
			LOG(LogInfo) << "ApiSystem::getLED > Found Lenovo Legion Go/Go 2 LED at " << entry;
		else if (scan == ES_LED_SCAN_UNIFIED)
			LOG(LogInfo) << "ApiSystem::getLED > Found UNIFIED LED at " << entry;
		else if (scan == ES_LED_SCAN_MONOCHROME)
		{
			LOG(LogInfo) << "ApiSystem::getLED > Found MONOCHROME LED at " << entry;
			writeMonoTrigger();
		}
		break;
	}

	if (mSystemLedType == LED_TYPE_NONE)
	{
		std::string fallback;
		mSystemLedType = static_cast<LED_TYPE>(es_led_fallback(found_addressable, &fallback, Utils::RustText::append));
		if (mSystemLedType == LED_TYPE_ADDRESSABLE)
			LOG(LogInfo) << "ApiSystem::getLED > Found ADDRESSABLE LED type";
		else
		{
			LED_COLOUR_NAME = fallback;
			return false;
		}
	}

	switch (es_led_read_plan(static_cast<uint8_t>(mSystemLedType), view(LED_COLOUR_NAME)))
	{
	case ES_LED_READ_WHITE:
		red = 255;
		green = 255;
		blue = 255;
		executeScript("batocera-led-handheld block_color_changes");
		return true;
	case ES_LED_READ_SETTINGS:
		getLEDColours(red, green, blue);
		executeScript("batocera-led-handheld block_color_changes");
		return true;
	case ES_LED_READ_FILE:
		if (Utils::FileSystem::exists(LED_COLOUR_NAME))
		{
			std::string colourValue = Utils::FileSystem::readAllText(LED_COLOUR_NAME);
			LedColor color;
			if (!color.read(colourValue))
				LOG(LogWarning) << "ApiSystem::getLED > unexpected color in " << LED_COLOUR_NAME << ": " << colourValue;

			red = color.values[0];
			green = color.values[1];
			blue = color.values[2];

			executeScript("batocera-led-handheld block_color_changes");   // temporarily prevent changes from external daemon
			LOG(LogInfo) << "ApiSystem::getLED > LED colours are:" << red << " " << green << " " << blue;

			return true;
		}
		return false;
	case ES_LED_READ_NONE:
	default:
		return false;
	}
}
