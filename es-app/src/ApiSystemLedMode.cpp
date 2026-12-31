#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "ApiSystemInternal.h"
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
#include <fstream>
#include <SDL3/SDL.h>

/*
#include "ApiSystemScripts.h"
*/

bool ApiSystem::isLEDEnabled()
{
	// Check batocera.conf for "led.enabled" setting, default to "1" (true) if not found
	return es_api_led_enabled(Utils::RustText::view(SystemConf::getInstance()->get("led.enabled")));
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
			const std::string lastColorStr = SystemConf::getInstance()->get("led.colour");
			int32_t color[3];
			es_api_led_setting_color(Utils::RustText::view(lastColorStr), &color);
			setLEDColours(color[0], color[1], color[2]);
		}
	}

	SystemConf::getInstance()->saveSystemConf();
}

bool ApiSystem::isLEDMonochrome()
{
	return (LED_COLOUR_NAME == "monochrome");
}
