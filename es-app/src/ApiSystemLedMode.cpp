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

bool ApiSystem::isLEDEnabled()
{
	// Check batocera.conf for "led.enabled" setting, default to "1" (true) if not found
	return SystemConf::getInstance()->get("led.enabled") != "0";
}

void ApiSystem::setLEDMode(const std::string& mode)
{
	SystemConf::getInstance()->set("led.mode", mode);
	SystemConf::getInstance()->saveSystemConf();

	executeScript("batocera-led-handheld unblock_color_changes");

	// the effects run for seconds, don't hold the UI while they play
	if (mode == "rainbow")
	{
		executeScript("batocera-led-handheld rainbow &");
	}
	else if (mode == "chroma")
	{
		executeScript("batocera-led-handheld chroma &");
	}
	else if (mode == "pulse")
	{
		executeScript("batocera-led-handheld pulse &");
	}
	else
	{
		// Fall back to the user's customized static colors
		int r, g, b;
		getLEDColours(r, g, b);
		setLEDColours(r, g, b);
	}
}

void ApiSystem::setLEDEnabled(bool enabled)
{
	SystemConf::getInstance()->set("led.enabled", enabled ? "1" : "0");

	if (!enabled)
	{
		setLEDColours(0, 0, 0);
	}
	else
	{
		std::string mode = SystemConf::getInstance()->get("led.mode");
		if (mode == "rainbow" || mode == "chroma" || mode == "pulse")
		{
			setLEDMode(mode);
		}
		else
		{
			std::string lastColorStr = SystemConf::getInstance()->get("led.colour");
			if (lastColorStr.empty())
				lastColorStr = "255 0 165";

			std::stringstream ss(lastColorStr);
			int r, g, b;
			ss >> r >> g >> b;

			setLEDColours(r, g, b);
		}
	}

	SystemConf::getInstance()->saveSystemConf();
}

bool ApiSystem::isLEDMonochrome()
{
	return (LED_COLOUR_NAME == "monochrome");
}
