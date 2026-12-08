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

void InputManager::computeLastKnownPlayersDeviceIndexes()
{
	std::map<int, InputConfig*> playerJoysticks = computePlayersConfigs();

	m_lastKnownPlayersDeviceIndexes.clear();
	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		auto playerJoystick = playerJoysticks[player];
		if (playerJoystick != nullptr)
		{
			PlayerDeviceInfo dev;
			dev.index = playerJoystick->getDeviceIndex();
			dev.batteryLevel = playerJoystick->getBatteryLevel();
			dev.isWheel = playerJoystick->isWheel();

			m_lastKnownPlayersDeviceIndexes[player] = dev;
		}
	}
}
