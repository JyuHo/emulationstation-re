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

void ApiSystem::getLEDColours(int& red, int& green, int& blue)
{
	std::string colourValue = SystemConf::getInstance()->get("led.colour");
	if (colourValue.empty())
		colourValue = "255 0 165";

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

	LOG(LogInfo) << "ApiSystem::getLEDColours > LED colours are: " << red << " " << green << " " << blue;
}

// multi_intensity follows the channel order of multi_index, which is not always "red green blue"
// (the Retroid Pocket 5 lists "blue green red")
static std::string ledMultiIntensity(const std::string& ledPath, int red, int green, int blue)
{
	std::string content;
	for (const auto& channel : Utils::String::split(Utils::String::trim(Utils::FileSystem::readAllText(ledPath + "/multi_index")), ' ', true))
	{
		int value = channel == "red" ? red : channel == "green" ? green
		    : channel == "blue"                                 ? blue
		                                                        : 0;
		content += (content.empty() ? "" : " ") + std::to_string(value);
	}

	if (content.empty())
		content = std::to_string(red) + " " + std::to_string(green) + " " + std::to_string(blue);

	return content;
}

void ApiSystem::setLEDColours(int red, int green, int blue)
{

	if (mSystemLedType == LED_TYPE_NONE)
		return;

	// We allow this check to be bypassed ONLY if we are turning the LEDs OFF (red=0, green=0, blue=0).
	if (red != 0 || green != 0 || blue != 0)
	{
		std::string currentMode = SystemConf::getInstance()->get("led.mode");
		if (currentMode == "rainbow" || currentMode == "chroma" || currentMode == "pulse")
		{
			return;
		}
	}

	// Ensure RGB values are within valid range
	if (red < 0)
		red = 0;
	if (red > 255)
		red = 255;
	if (green < 0)
		green = 0;
	if (green > 255)
		green = 255;
	if (blue < 0)
		blue = 0;
	if (blue > 255)
		blue = 255;

	if (mSystemLedType == LED_TYPE_UNIFIED)
	{
		if (LED_COLOUR_NAME.empty() || LED_COLOUR_NAME == "notfound")
			return;

		if (LED_COLOUR_NAME == "cubexx" || LED_COLOUR_NAME == "rg_vita_pro" || LED_COLOUR_NAME == "legiongos" || LED_COLOUR_NAME == "legiongo" || LED_COLOUR_NAME == "rg55g1")
		{
			executeScript("batocera-led-handheld set_color_force_dec " +
			    std::to_string(red) + " " +
			    std::to_string(green) + " " +
			    std::to_string(blue));
		}
		// Handle monochrome power state mappings (1 = ON, 0 = OFF)
		else if (LED_COLOUR_NAME == "monochrome")
		{
			int brightnessValue = (red > 0 || green > 0 || blue > 0) ? 1 : 0;
			std::vector<std::string> mono_nodes = { "left_joystick", "right_joystick", "left_side", "right_side" };
			for (const auto& node : mono_nodes)
			{
				std::string path = "/sys/class/leds/" + node + "/brightness";
				if (Utils::FileSystem::exists(path))
				{
					Utils::FileSystem::writeAllText(path, std::to_string(brightnessValue) + "\n");
				}
			}
		}
		else if (LED_COLOUR_NAME.find("rgb:l") != std::string::npos)
		{
			auto allLeds = Utils::FileSystem::getDirContent("/sys/class/leds");
			for (const auto& ledPath : allLeds)
			{
				if (ledPath.find("/rgb:l") != std::string::npos ||
				    ledPath.find("/rgb:r") != std::string::npos)
				{
					std::string intensityPath = ledPath + "/multi_intensity";
					if (Utils::FileSystem::exists(intensityPath))
					{
						Utils::FileSystem::writeAllText(intensityPath, ledMultiIntensity(ledPath, red, green, blue));
					}
				}
			}
		}
		else
		{
			std::string content = std::to_string(red) + " " + std::to_string(green) + " " + std::to_string(blue);
			Utils::FileSystem::writeAllText(LED_COLOUR_NAME, content);
		}
	}
	else if (mSystemLedType == LED_TYPE_ADDRESSABLE)
	{
		static std::vector<std::string> r_files, g_files, b_files;
		if (r_files.empty())
		{
			auto all_files = Utils::FileSystem::getDirContent("/sys/class/leds");
			for (const auto& file : all_files)
			{
				if (file.find(":r") != std::string::npos)
					r_files.push_back(file + "/brightness");
				if (file.find(":g") != std::string::npos)
					g_files.push_back(file + "/brightness");
				if (file.find(":b") != std::string::npos)
					b_files.push_back(file + "/brightness");
			}
		}

		// the raw channels have no group brightness, so apply it to the colour
		std::string brightnessStr = SystemConf::getInstance()->get("led.brightness");
		int brightness = brightnessStr.empty() ? 100 : Utils::String::toInteger(brightnessStr);
		if (brightness < 0)
			brightness = 0;
		if (brightness > 100)
			brightness = 100;

		float factor = brightness / 100.0f;
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		red = static_cast<int>(red * factor + 0.5f);
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		green = static_cast<int>(green * factor + 0.5f);
		// NOLINTNEXTLINE(bugprone-incorrect-roundings)
		blue = static_cast<int>(blue * factor + 0.5f);

		for (const auto& file : r_files)
			Utils::FileSystem::writeAllText(file, std::to_string(red));
		for (const auto& file : g_files)
			Utils::FileSystem::writeAllText(file, std::to_string(green));
		for (const auto& file : b_files)
			Utils::FileSystem::writeAllText(file, std::to_string(blue));
	}
}
