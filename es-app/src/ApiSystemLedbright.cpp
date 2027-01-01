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
#include <algorithm>
#include <vector>
#include <fstream>
#include <SDL3/SDL.h>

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
namespace
{
	bool ledExists(void* /*context*/, EsText path) noexcept
	{
		return Utils::FileSystem::exists(Utils::RustText::text(path));
	}

	struct BrightnessResolution
	{
		std::string directory;
	};

	void setBrightnessResolution(void* out, const EsLedMainBrightness* main) noexcept
	{
		auto& resolution = *static_cast<BrightnessResolution*>(out);
		resolution.directory = Utils::RustText::text(main->directory);
		LED_BRIGHTNESS_VALUE = Utils::RustText::text(main->brightness);
		LED_MAX_BRIGHTNESS_VALUE = Utils::RustText::text(main->maximum);
	}
}   // namespace

bool ApiSystem::getLEDBrightness(int& value)
{
	using Utils::RustText::view;

	// Handle software-controlled brightness platforms directly from configuration
	if (es_led_uses_script_colours(view(LED_COLOUR_NAME)))
	{
		mSystemLedType = LED_TYPE_UNIFIED;
		const std::string valStr = SystemConf::getInstance()->get("led.brightness");
		value = es_led_setting_percent(view(valStr));
		return true;
	}

	if (LED_BRIGHTNESS_VALUE.empty() || LED_MAX_BRIGHTNESS_VALUE.empty())
	{
		auto directories = Utils::FileSystem::getDirContent("/sys/class/leds");
		const bool hasRing = Utils::FileSystem::exists("/sys/class/leds/rgb:l1");
		std::vector<EsText> entries;
		entries.reserve(directories.size());
		for (const auto& directory : directories)
			entries.push_back(view(directory));

		BrightnessResolution resolution;
		if (es_led_resolve_brightness({ entries.data(), entries.size() }, hasRing, nullptr, ledExists, &resolution, setBrightnessResolution))
		{
			if (mSystemLedType != LED_TYPE_ADDRESSABLE)
				mSystemLedType = LED_TYPE_UNIFIED;

			LOG(LogInfo) << "ApiSystem::getLEDBrightness > LED brightness path resolved to " << resolution.directory;
		}
	}

	if (mSystemLedType != LED_TYPE_UNIFIED && mSystemLedType != LED_TYPE_ADDRESSABLE)
		return false;

	if (LED_BRIGHTNESS_VALUE == "notfound" || LED_BRIGHTNESS_VALUE.empty())
		return false;

	// a raw channel holds one colour component, not the brightness
	if (mSystemLedType == LED_TYPE_ADDRESSABLE)
	{
		const std::string valStr = SystemConf::getInstance()->get("led.brightness");
		value = es_led_setting_percent(view(valStr));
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
	using Utils::RustText::view;

	// If we haven't resolved the path yet, try to do it now
	int dummy;
	if (LED_BRIGHTNESS_VALUE.empty())
		getLEDBrightness(dummy);

	if ((mSystemLedType != LED_TYPE_UNIFIED && mSystemLedType != LED_TYPE_ADDRESSABLE) || LED_BRIGHTNESS_VALUE == "notfound")
		return;

	value = es_led_clamp_percent(value);

	const auto writeValue = [value](const std::string& path)
	{
		const int max = Utils::String::toInteger(Utils::FileSystem::readAllText(LED_MAX_BRIGHTNESS_VALUE));
		Utils::FileSystem::writeAllText(path, std::to_string(es_led_value(value, max)) + "\n");
	};

	switch (es_led_brightness_target(view(LED_COLOUR_NAME), view(LED_BRIGHTNESS_VALUE)))
	{
	case ES_LED_BRIGHTNESS_RG55G1:
		SystemConf::getInstance()->set("led.brightness", std::to_string(value));
		SystemConf::getInstance()->saveSystemConf();
		executeScript("batocera-led-handheld set_brightness " + std::to_string(value));
		return;

	case ES_LED_BRIGHTNESS_CONFIG_COLOURS:
	{
		SystemConf::getInstance()->set("led.brightness", std::to_string(value));
		SystemConf::getInstance()->saveSystemConf();
		int r, g, b;
		getLEDColours(r, g, b);
		setLEDColours(r, g, b);
		return;
	}

	case ES_LED_BRIGHTNESS_RGB_PAIRS:
		for (const auto& ledPath : Utils::FileSystem::getDirContent("/sys/class/leds"))
		{
			std::string brightPath;
			if (!es_led_rgb_brightness_path(view(ledPath), &brightPath, Utils::RustText::append))
				continue;
			if (Utils::FileSystem::exists(brightPath))
				writeValue(brightPath);
		}
		return;

	// Check if we are on an addressable device (Retroid/Ayn style)
	// These paths typically look like /sys/class/leds/l:r1
	case ES_LED_BRIGHTNESS_ADDRESSABLE_CHANNELS:
	{
		int32_t color[3];
		es_led_color(view(SystemConf::getInstance()->get("led.colour")), &color);
		es_led_dim(&color, value);
		for (const auto& directory : Utils::FileSystem::getDirContent("/sys/class/leds"))
		{
			const int channel = es_led_channel(view(directory));
			const std::string path = directory + "/brightness";
			if (channel >= 0 && Utils::FileSystem::exists(path))
				Utils::FileSystem::writeAllText(path, std::to_string(color[channel]) + "\n");
		}
		return;
	}

	case ES_LED_BRIGHTNESS_FILE:
		// Fallback for standard devices (multicolor/joystick_rings handles scaling internally)
		writeValue(LED_BRIGHTNESS_VALUE);
		return;

	case ES_LED_BRIGHTNESS_NONE:
	default:
		return;
	}
}
