#include "ApiKeys.h"
#include "system/SystemServices.h"
#include <atomic>
#include "ApiSystem.h"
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

std::vector<Hotkey> ApiSystem::getJoysticksHotkeys()
{
	std::vector<Hotkey> hotkeys;

	LOG(LogDebug) << "ApiSystem::getJoysticksHotkeys";

	auto res = executeEnumerationScript("batocera-joysticks-hotkeys");

	std::string data = Utils::String::join(res, "\n");
	if (data.empty())
	{
		LOG(LogError) << "List is empty";
		return hotkeys;
	}

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_string(data.c_str());
	if (!result)
	{
		LOG(LogError) << "Unable to parse hotkeys";
		return hotkeys;
	}

	pugi::xml_node root = doc.child("hotkeys");
	if (!root)
	{
		LOG(LogError) << "Could not find <hotkeys> node";
		return hotkeys;
	}

	for (pugi::xml_node hotkey = root.child("hotkey"); hotkey; hotkey = hotkey.next_sibling("hotkey"))
	{
		Hotkey hk;

		if (hotkey.attribute("button"))
			hk.button = hotkey.attribute("button").as_string();

		if (hotkey.attribute("action"))
			hk.action = hotkey.attribute("action").as_string();

		if (hotkey.attribute("default"))
			hk.default_action = hotkey.attribute("default").as_string();

		hotkeys.push_back(hk);
	}
	return hotkeys;
}

std::vector<std::string> ApiSystem::getJoysticksHotkeysValues()
{
	return executeEnumerationScript("batocera-joysticks-hotkeys --values");
}

std::vector<std::string> ApiSystem::getGlobalHotkeysValues()
{
	std::vector<std::string> hotkeys;

	LOG(LogDebug) << "ApiSystem::getGlobalHotkeysValues";

	auto res = executeEnumerationScript("batocera-hotkeys --values");

	std::string data = Utils::String::join(res, "\n");
	if (data.empty())
	{
		LOG(LogError) << "List is empty";
		return hotkeys;
	}

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_string(data.c_str());
	if (!result)
	{
		LOG(LogError) << "Unable to parse hotkeys values";
		return hotkeys;
	}

	pugi::xml_node root = doc.child("mapping");
	if (!root)
	{
		LOG(LogError) << "Could not find <mapping> node";
		return hotkeys;
	}

	for (pugi::xml_node key = root.child("key"); key; key = key.next_sibling("key"))
	{

		if (key.attribute("name"))
		{
			std::string key_name = key.attribute("name").as_string();
			hotkeys.push_back(key_name);
		}
	}

	return hotkeys;
}

void ApiSystem::setJoysticksHotkeys(const std::vector<Hotkey>& hotkeys)
{
	LOG(LogDebug) << "ApiSystem::setJoysticksHotkeys";

	std::string params;
	for (unsigned int h = 0; h < hotkeys.size(); h++)
	{
		// NOLINTNEXTLINE(performance-inefficient-string-concatenation)
		params = params + " --" + hotkeys[h].button + " " + hotkeys[h].action;
	}
	executeScript("batocera-joysticks-hotkeys " + params);
}

std::vector<GlobalHotkey> ApiSystem::detectGlobalHotkeys()
{
	std::vector<GlobalHotkey> hotkeys;

	LOG(LogDebug) << "ApiSystem::detectGlobalHotkey";

	auto res = executeEnumerationScript("batocera-hotkeys --detect");

	std::string data = Utils::String::join(res, "\n");
	if (data.empty())
	{
		LOG(LogError) << "List is empty";
		return hotkeys;
	}

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_string(data.c_str());
	if (!result)
	{
		LOG(LogError) << "Unable to parse hotkeys";
		return hotkeys;
	}

	pugi::xml_node root = doc.child("keys");
	if (!root)
	{
		LOG(LogError) << "Could not find <keys> node";
		return hotkeys;
	}

	for (pugi::xml_node key = root.child("key"); key; key = key.next_sibling("key"))
	{
		GlobalHotkey hk;

		if (key.attribute("key"))
			hk.key = key.attribute("key").as_string();

		if (key.attribute("config"))
			hk.device_config = key.attribute("config").as_string();

		hotkeys.push_back(hk);
	}
	return hotkeys;
}

std::vector<GlobalHotkey> ApiSystem::getGlobalHotkeys()
{
	std::vector<GlobalHotkey> hotkeys;

	LOG(LogDebug) << "ApiSystem::getGlobalHotkeys";

	auto res = executeEnumerationScript("batocera-hotkeys");

	std::string data = Utils::String::join(res, "\n");
	if (data.empty())
	{
		LOG(LogError) << "List is empty";
		return hotkeys;
	}

	pugi::xml_document doc;
	pugi::xml_parse_result result = doc.load_string(data.c_str());
	if (!result)
	{
		LOG(LogError) << "Unable to parse hotkeys";
		return hotkeys;
	}

	pugi::xml_node root = doc.child("hotkeys");
	if (!root)
	{
		LOG(LogError) << "Could not find <hotkeys> node";
		return hotkeys;
	}

	for (pugi::xml_node device = root.child("device"); device; device = device.next_sibling("device"))
	{

		for (pugi::xml_node hotkey = device.child("hotkey"); hotkey; hotkey = hotkey.next_sibling("hotkey"))
		{

			GlobalHotkey hk;

			if (device.attribute("fancy_name"))
				hk.device_fancy_name = device.attribute("fancy_name").as_string();

			if (device.attribute("config"))
				hk.device_config = device.attribute("config").as_string();

			if (hotkey.attribute("key"))
				hk.key = hotkey.attribute("key").as_string();

			if (hotkey.attribute("action"))
				hk.action = hotkey.attribute("action").as_string();

			hotkeys.push_back(hk);
		}
	}

	return hotkeys;
}

void ApiSystem::setGlobalHotkey(const std::string& config, const std::string& key, const std::string& action)
{
	LOG(LogDebug) << "ApiSystem::setGlobalHotkey";
	executeScript("batocera-hotkeys --set --config " + config + " --key " + key + " --action " + action);
}

void ApiSystem::removeGlobalHotkey(const std::string& config, const std::string& key)
{
	LOG(LogDebug) << "ApiSystem::removeGlobalHotkey";
	executeScript("batocera-hotkeys --remove --config " + config + " --key " + key);
}
