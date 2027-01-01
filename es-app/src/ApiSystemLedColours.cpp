#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "ApiSystemInternal.h"
#include "LedColor.h"
#include "es_rust_led.h"
#include "es_rust.h"
#include "utils/RustText.h"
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
#include <algorithm>
#include <vector>
#include <fstream>
#include <SDL3/SDL.h>

/*
#include "ApiSystemScripts.h"
*/

void ApiSystem::getLEDColours(int& red, int& green, int& blue)
{
	std::string colourValue = SystemConf::getInstance()->get("led.colour");
	LedColor color;
	if (!color.read(colourValue) && !colourValue.empty())
		LOG(LogWarning) << "ApiSystem::getLEDColours > led.colour is not a color: " << colourValue;

	red = color.values[0];
	green = color.values[1];
	blue = color.values[2];

	LOG(LogInfo) << "ApiSystem::getLEDColours > LED colours are: " << red << " " << green << " " << blue;
}

// multi_intensity follows the channel order of multi_index, which is not always "red green blue"
// (the Retroid Pocket 5 lists "blue green red")
static std::string ledMultiIntensity(const std::string& ledPath, const LedColor& color)
{
	return color.toText(Utils::FileSystem::readAllText(ledPath + "/multi_index"));
}

void ApiSystem::setLEDColours(int red, int green, int blue)
{
	using Utils::RustText::view;

	if (mSystemLedType == LED_TYPE_NONE)
		return;

	// We allow this check to be bypassed ONLY if we are turning the LEDs OFF (red=0, green=0, blue=0).
	const std::string currentMode = SystemConf::getInstance()->get("led.mode");
	if (!es_api_led_colors_allowed(view(currentMode), red, green, blue))
		return;

	// Ensure RGB values are within valid range
	int32_t values[3] = { red, green, blue };
	es_led_clamp_colour(&values);
	red = values[0];
	green = values[1];
	blue = values[2];

	const LedColor color{ { red, green, blue } };
	switch (es_led_colour_target(static_cast<uint8_t>(mSystemLedType), view(LED_COLOUR_NAME)))
	{
	case ES_LED_COLOUR_NONE:
		return;

	case ES_LED_COLOUR_SCRIPT:
		executeScript("batocera-led-handheld set_color_force_dec " + color.toText());
		break;

	case ES_LED_COLOUR_MONOCHROME:
	{
		// Handle monochrome power state mappings (1 = ON, 0 = OFF)
		const int brightnessValue = es_led_monochrome_power(red, green, blue);
		std::vector<std::string> nodes;
		es_led_mono_node_paths(view("brightness"), &nodes, Utils::RustText::addItem);
		for (const auto& path : nodes)
			if (Utils::FileSystem::exists(path))
				Utils::FileSystem::writeAllText(path, std::to_string(brightnessValue) + "\n");
		break;
	}

	case ES_LED_COLOUR_RGB_PAIRS:
	{
		auto allLeds = Utils::FileSystem::getDirContent("/sys/class/leds");
		for (const auto& ledPath : allLeds)
		{
			if (!es_led_rgb_pair(view(ledPath)))
				continue;
			std::string intensityPath = ledPath + "/multi_intensity";
			if (Utils::FileSystem::exists(intensityPath))
				Utils::FileSystem::writeAllText(intensityPath, ledMultiIntensity(ledPath, color));
		}
		break;
	}

	case ES_LED_COLOUR_FILE:
		Utils::FileSystem::writeAllText(LED_COLOUR_NAME, color.toText());
		break;

	case ES_LED_COLOUR_ADDRESSABLE:
	{
		static std::vector<std::string> r_files, g_files, b_files;
		if (r_files.empty())
		{
			auto allFiles = Utils::FileSystem::getDirContent("/sys/class/leds");
			std::vector<EsText> entries;
			entries.reserve(allFiles.size());
			for (const auto& file : allFiles)
				entries.push_back(view(file));
			es_led_addressable_files({ entries.data(), entries.size() }, &r_files, &g_files, &b_files, Utils::RustText::addItem);
		}

		// the raw channels have no group brightness, so apply it to the colour
		const std::string brightnessStr = SystemConf::getInstance()->get("led.brightness");
		int32_t dimmed[3] = { red, green, blue };
		es_led_dim(&dimmed, es_led_setting_percent(view(brightnessStr)));

		for (const auto& file : r_files)
			Utils::FileSystem::writeAllText(file, std::to_string(dimmed[0]));
		for (const auto& file : g_files)
			Utils::FileSystem::writeAllText(file, std::to_string(dimmed[1]));
		for (const auto& file : b_files)
			Utils::FileSystem::writeAllText(file, std::to_string(dimmed[2]));
		break;
	}
	}
}
