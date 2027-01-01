#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
#include "ApiSystemInternal.h"
#include "es_rust.h"
#include "es_rust_api_system.h"
#include "es_rust_led.h"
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
	std::string command;
	if (es_api_led_mode_command(Utils::RustText::view(mode), &command, Utils::RustText::append))
		executeScript(command);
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
		if (es_api_led_mode_effect(Utils::RustText::view(mode)))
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
	return es_led_is_monochrome(Utils::RustText::view(LED_COLOUR_NAME));
}
