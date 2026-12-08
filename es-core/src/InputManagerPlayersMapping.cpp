#include "InputManager.h"

#include "utils/FileSystemUtil.h"
#include "CECInput.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "Window.h"
#include <pugixml/src/pugixml.hpp>
#include <SDL3/SDL.h>
#include <iostream>
#include <assert.h>
#include "Settings.h"
#include <algorithm>
#include <mutex>
#include "utils/StringUtil.h"
#include "LocaleES.h"
#include "Paths.h"
#include <es-launcher/EvdevLayout.h>
#include "GunManager.h"
#include "renderers/Renderer.h"
#include <fstream>
#include <set>

#ifdef HAVE_UDEV
#include <libudev.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <linux/input.h>
#include <unistd.h>
#endif

#define KEYBOARD_GUID_STRING "-1"
#define CEC_GUID_STRING "-2"
#define GUN_GUID_STRING "-4"

#include "InputManagerInternal.h"

std::map<int, InputConfig*> InputManager::computePlayersConfigs()
{
	std::unique_lock<std::mutex> lock(mJoysticksLock);

	std::vector<InputConfig*> availableConfigured;
	for (auto conf : mInputConfigs)
		if (conf.second != nullptr && conf.second->isConfigured())
			availableConfigured.push_back(conf.second);

	std::sort(availableConfigured.begin(), availableConfigured.end(), [](InputConfig* a, InputConfig* b) -> bool
	    {
		std::string pathA = a->getSortDevicePath();
		std::string pathB = b->getSortDevicePath();

		if (pathA != pathB)
			return pathA < pathB;

		return a->getDeviceIndex() < b->getDeviceIndex(); });

	// associer le input au joueur
	// enlever des disponibles
	std::map<int, InputConfig*> playerJoysticks;

	// First loop, search for PATH. Ultra High Priority
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		std::string playerConfigPath = Settings::getInstance()->getString(Utils::String::format("INPUT P%iPATH", player + 1));
		if (!playerConfigPath.empty())
		{
			for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
			{
				InputConfig* config = *it1;
				if (playerConfigPath == config->getSortDevicePath())
				{
					availableConfigured.erase(it1);
					playerJoysticks[player] = config;
					break;
				}
			}
		}
	}

	// First loop, search for GUID + NAME. High Priority
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		if (playerJoysticks.find(player) != playerJoysticks.cend())
			continue;

		std::string playerConfigName = Settings::getInstance()->getString(Utils::String::format("INPUT P%iNAME", player + 1));
		std::string playerConfigGuid = Settings::getInstance()->getString(Utils::String::format("INPUT P%iGUID", player + 1));

		for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
		{
			InputConfig* config = *it1;
			if (playerConfigName == config->getDeviceName() && playerConfigGuid == config->getDeviceGUIDString())
			{
				availableConfigured.erase(it1);
				playerJoysticks[player] = config;
				break;
			}
		}
	}

	// Second loop, search for NAME. Low Priority
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		if (playerJoysticks.find(player) != playerJoysticks.cend())
			continue;

		std::string playerConfigName = Settings::getInstance()->getString(Utils::String::format("INPUT P%dNAME", player + 1));

		for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
		{
			InputConfig* config = *it1;
			if (playerConfigName == config->getDeviceName())
			{
				availableConfigured.erase(it1);
				playerJoysticks[player] = config;
				break;
			}
		}
	}

	// Last loop, search for free controllers for remaining players.
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		if (playerJoysticks.find(player) != playerJoysticks.cend())
			continue;

		// si aucune config a été trouvé pour le joueur, on essaie de lui filer un libre
		for (auto it1 = availableConfigured.begin(); it1 != availableConfigured.end(); ++it1)
		{
			playerJoysticks[player] = *it1;
			availableConfigured.erase(it1);
			break;
		}
	}

	// in case of hole (player 1 missing, but player 4 set, fill the holes with last players joysticks)
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		if (playerJoysticks.find(player) != playerJoysticks.cend())
			continue;

		for (int repplayer = MAX_PLAYERS; repplayer > player; repplayer--)
		{
			if (playerJoysticks[player] == nullptr && playerJoysticks[repplayer] != nullptr)
			{
				playerJoysticks[player] = playerJoysticks[repplayer];
				playerJoysticks[repplayer] = nullptr;
			}
		}
	}

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		auto it = playerJoysticks.find(player);
		if (it == playerJoysticks.cend() || it->second == nullptr)
			continue;

		LOG(LogInfo) << "computePlayersConfigs : Player " << player << " => " << it->second->getDevicePath();
	}

	return playerJoysticks;
}
