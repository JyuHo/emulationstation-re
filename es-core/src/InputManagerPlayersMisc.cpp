#include "InputManager.h"

#include "utils/FileSystemUtil.h"
#include "CECInput.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "Window.h"
#include "utils/XmlDocument.h"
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

int InputManager::getNumConfiguredDevices()
{
	int num = 0;

	for (auto it = mInputConfigs.cbegin(); it != mInputConfigs.cend(); it++)
		if (it->second && it->second->isConfigured())
			num++;

	if (mKeyboardInputConfig && mKeyboardInputConfig->isConfigured())
		num++;

	if (mCECInputConfig && mCECInputConfig->isConfigured())
		num++;

	// Mouse input is hardcoded & not configurable with es_input.cfg
	// Gun input is hardcoded & not configurable with es_input.cfg

	return num;
}

std::string InputManager::configureEmulators()
{
	std::map<int, InputConfig*> playerJoysticks = computePlayersConfigs();
	std::stringstream command;

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		InputConfig* playerInputConfig = playerJoysticks[player];
		if (playerInputConfig != nullptr)
		{
			command << "-p" << player + 1 << "index " << playerInputConfig->getDeviceIndex();
			command << " -p" << player + 1 << "guid " << playerInputConfig->getDeviceGUIDString();
			// the name comes from the pad: none of its characters may reach the shell
			command << " -p" << player + 1 << "name " << Utils::String::shellQuote(playerInputConfig->getDeviceName());
			command << " -p" << player + 1 << "nbbuttons " << playerInputConfig->getDeviceNbButtons();
			command << " -p" << player + 1 << "nbhats " << playerInputConfig->getDeviceNbHats();
			command << " -p" << player + 1 << "nbaxes " << playerInputConfig->getDeviceNbAxes();
			command << " ";
		}
	}

	// the launcher reads the configs resolved here instead of searching every es_input.cfg
	Utils::Xml::Document doc;
	Utils::Xml::Node root = doc.root().appendChild("inputList");
	for (int player = 0; player < MAX_PLAYERS; player++)
		if (playerJoysticks[player] != nullptr)
			playerJoysticks[player]->writeToXML(root);
	doc.save(Paths::getRuntimePath() + "/es_input_players.cfg", true);

	LOG(LogInfo) << "Configure emulators command : " << command.str().c_str();
	return command.str();
}

void InputManager::updateBatteryLevel(int id, const std::string& device, const std::string& devicePath, int level)
{
	bool changed = false;

	mJoysticksLock.lock();

	for (auto joy : mJoysticks)
	{
		InputConfig* config = getInputConfigByDevice(joy.first);
		if (config != nullptr && config->isConfigured())
		{
			if (!devicePath.empty())
			{
				if (Utils::String::compareIgnoreCase(config->getDevicePath(), devicePath) == 0)
				{
					config->updateBatteryLevel(level);
					changed = true;
				}
			}
			else
			{
				if (Utils::String::compareIgnoreCase(config->getDeviceGUIDString(), device) == 0)
				{
					config->updateBatteryLevel(level);
					changed = true;
				}
			}
		}
	}

	mJoysticksLock.unlock();

	if (changed)
		computeLastKnownPlayersDeviceIndexes();
}

void InputManager::updateGuns(Window* window)
{
	if (mGunManager)
		mGunManager->updateGuns(window);
}

void InputManager::sendMouseClick(Window* window, int button)
{
	window->input(getInputConfigByDevice(DEVICE_MOUSE), Input(DEVICE_MOUSE, TYPE_BUTTON, button, true, false));
	window->input(getInputConfigByDevice(DEVICE_MOUSE), Input(DEVICE_MOUSE, TYPE_BUTTON, button, false, false));
}
