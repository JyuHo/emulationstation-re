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

// SO HEY POTENTIAL POOR SAP WHO IS TRYING TO MAKE SENSE OF ALL THIS (by which I mean my future self)
// There are like four distinct IDs used for joysticks (crazy, right?)
// 1. Device index - this is the "lowest level" identifier, and is just the Nth joystick plugged in to the system (like /dev/js#).
//    It can change even if the device is the same, and is only used to open joysticks (required to receive SDL events).
// 2. SDL_JoystickID - this is an ID for each joystick that is supposed to remain consistent between plugging and unplugging.
//    ES doesn't care if it does, though.
// 3. "Device ID" - this is something I made up and is what InputConfig's getDeviceID() returns.
//    This is actually just an SDL_JoystickID (also called instance ID), but -1 means "keyboard" instead of "error."
// 4. Joystick GUID - this is some squashed version of joystick vendor, version, and a bunch of other device-specific things.
//    It should remain the same across runs of the program/system restarts/device reordering and is what I use to identify which joystick to load.

// hack for cec support
int SDL_USER_CECBUTTONDOWN = -1;
int SDL_USER_CECBUTTONUP = -1;

std::mutex mJoysticksLock;

InputManager* InputManager::mInstance = NULL;
Delegate<IJoystickChangedEvent> InputManager::joystickChanged;

InputManager::InputManager() : mGunManager(nullptr), mMouseButtonsInputConfig(nullptr), mKeyboardInputConfig(nullptr), mGunInputConfig(nullptr), mCECInputConfig(nullptr)
{
}

InputManager::~InputManager()
{
	deinit();
}

InputManager* InputManager::getInstance()
{
	if (!mInstance)
		mInstance = new InputManager();

	return mInstance;
}

int InputManager::getNumJoysticks()
{
	std::unique_lock<std::mutex> lock(mJoysticksLock);
	return (int)mJoysticks.size();
}

InputConfig* InputManager::getInputConfigByDevice(int device)
{
	if (device == DEVICE_KEYBOARD)
		return mKeyboardInputConfig;

	if (device == DEVICE_CEC)
		return mCECInputConfig;

	if (device == DEVICE_MOUSE)
		return mMouseButtonsInputConfig;

	if (device == DEVICE_GUN)
		return mGunInputConfig;

	auto it = mInputConfigs.find(device);
	if (it == mInputConfigs.cend())
		return nullptr;

	return it->second;
}

void InputManager::doOnFinish()
{
	if (!initialized())
		return;

	std::string path = getConfigPath();
	if (!Utils::FileSystem::exists(path))
		return;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Error parsing input config: " << error;
		return;
	}

	for (const auto& action : doc.root().child("inputList").children("inputAction"))
	{
		if (action.attribute("type") != "onfinish")
			continue;

		for (const auto& command : action.children("command"))
		{
			std::string tocall = command.text();

			LOG(LogInfo) << "	" << tocall;
			std::cout << "==============================================\ninput config finish command:\n";
			int exitCode = Utils::Platform::ProcessStartInfo(tocall).run();
			std::cout << "==============================================\n";

			if (exitCode != 0)
				LOG(LogWarning) << "...launch terminated with nonzero exit code " << exitCode << "!";
		}
		return;   // only the first one
	}
}

bool InputManager::initialized() const
{
	return mKeyboardInputConfig != NULL;
}

std::vector<InputConfig*> InputManager::getInputConfigs()
{
	std::vector<InputConfig*> ret;

	std::map<int, InputConfig*> playerJoysticks = computePlayersConfigs();

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		auto playerJoystick = playerJoysticks[player];
		if (playerJoystick != nullptr && playerJoystick->isConfigured())
			ret.push_back(playerJoystick);
	}

	return ret;
}

std::vector<InputConfig*> InputManager::getJoystickConfigs()
{
	std::unique_lock<std::mutex> lock(mJoysticksLock);

	std::vector<InputConfig*> ret;
	for (const auto& [id, config] : mInputConfigs)
		if (config != nullptr)
			ret.push_back(config);

	return ret;
}
