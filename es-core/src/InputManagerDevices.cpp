#include "InputManager.h"
#include "InputManagerInternal.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"

#include "utils/FileSystemUtil.h"
#include "CECInput.h"
#include "Log.h"
#include "utils/Platform.h"
#include "Scripting.h"
#include "Window.h"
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

void InputManager::clearJoysticks()
{
	mJoysticksLock.lock();

	for (auto iter = mJoysticks.begin(); iter != mJoysticks.end(); iter++)
		SDL_CloseJoystick(iter->second);

	mJoysticks.clear();

	for (auto iter = mInputConfigs.begin(); iter != mInputConfigs.end(); iter++)
		if (iter->second)
			delete iter->second;

	mInputConfigs.clear();

	mPrevAxisValues.clear();

	mJoysticksLock.unlock();
}

void InputManager::rebuildAllJoysticks(bool deinit)
{
	if (deinit)
		SDL_SetJoystickEventsEnabled(false);

	clearJoysticks();

	if (deinit)
		SDL_QuitSubSystem(SDL_INIT_JOYSTICK);

	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, Settings::getInstance()->getBool("BackgroundJoystickInput") ? "1" : "0");

	// Read the pads through Linux evdev, never through SDL's HIDAPI drivers: RetroArch's udev
	// driver sees them that way, and through evdev SDL2 and SDL3 give a pad the same GUID and the
	// same button and axis numbers, so the mappings made in ES work in every emulator (es-launcher
	// starts them with SDL_JOYSTICK_HIDAPI=0 too). The SDL_JOYSTICK_HIDAPI variable overrides it.
	// Windows has no evdev: there, SDL knows the pads better.
#ifdef __linux__
	SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
#endif
	// Every hat is a hat, as in RetroArch: SDL would otherwise guess, and could make a d-pad two axes
	SDL_SetHint(SDL_HINT_JOYSTICK_LINUX_DIGITAL_HATS, "1");
	SDL_InitSubSystem(SDL_INIT_JOYSTICK);

	mJoysticksLock.lock();

	int numJoysticks = 0;
	SDL_JoystickID* joystickIds = SDL_GetJoysticks(&numJoysticks);

	for (int idx = 0; idx < numJoysticks; idx++)
	{
		// open joystick & add to our list
		SDL_JoystickID joyId = joystickIds[idx];
		SDL_Joystick* joy = SDL_OpenJoystick(joyId);
		if (joy == nullptr)
			continue;

		char guid[40];
		SDL_GUIDToString(SDL_GetJoystickGUID(joy), guid, sizeof(guid));

		// SDL_GetJoystickName can return NULL. InputConfig takes a const std::string&,
		// and operator<<(const char*) with NULL is undefined behaviour too.
		const char* joyName = SDL_GetJoystickName(joy);
		std::string deviceName = (joyName != nullptr) ? joyName : "Unknown joystick";

		mJoysticks.erase(joyId);
		mJoysticks[joyId] = joy;

		// create the InputConfig
		auto cfg = mInputConfigs.find(joyId);
		if (cfg != mInputConfigs.cend())
		{
			if (cfg->second != nullptr)
				delete cfg->second;

			mInputConfigs.erase(joyId);
		}

		// when SDL has no device path, store a value containing index + guid
		std::string devicePath;
		es_core_fallback_device_path(idx, Utils::RustText::view(guid), &devicePath, Utils::RustText::append);

		if (const char* sdlPath = SDL_GetJoystickPath(joy))
			devicePath = sdlPath;

		mInputConfigs[joyId] = new InputConfig(joyId, idx, deviceName, guid, SDL_GetNumJoystickButtons(joy), SDL_GetNumJoystickHats(joy), SDL_GetNumJoystickAxes(joy), devicePath);

		if (!loadInputConfig(mInputConfigs[joyId]))
		{
			std::string mappingString;

			// The gamecontrollerdb.txt files are loaded into SDL itself (see rebuildAllJoysticks,
			// right after SDL_InitSubSystem), so SDL applies them with its own GUID matching rules
			// and with the right priority. Those files must never be parsed by hand : SDL compares
			// the full GUID, including the backend byte, and a DirectInput entry must not be applied
			// to the same pad seen through XInput, RAWINPUT or HIDAPI.
			if (SDL_IsGamepad(joyId))
			{
				char* sdlMapping = SDL_GetGamepadMappingForID(joyId);
				if (sdlMapping != nullptr)
				{
					mappingString = sdlMapping;
					SDL_free(sdlMapping);   // SDL allocates this string, the caller owns it
				}
			}

			if (!mappingString.empty() && loadFromSdlMapping(mInputConfigs[joyId], mappingString))
			{
				InputManager::getInstance()->writeDeviceConfig(mInputConfigs[joyId]);
				LOG(LogInfo) << "Creating joystick from SDL Game Controller mapping " << deviceName << " (GUID: " << guid << ", instance ID: " << joyId << ", device index: " << idx << ", device path : " << devicePath << ").";
			}
			else
				LOG(LogInfo) << "Added unconfigured joystick " << deviceName << " (GUID: " << guid << ", instance ID: " << joyId << ", device index: " << idx << ", device path : " << devicePath << ").";
		}
		else
			LOG(LogInfo) << "Added known joystick " << deviceName << " (GUID: " << guid << ", instance ID: " << joyId << ", device index: " << idx << ", device path : " << devicePath << ").";

		// set up the prevAxisValues
		int numAxes = SDL_GetNumJoystickAxes(joy);
		if (numAxes < 0)
			numAxes = 0;

		mPrevAxisValues[joyId] = std::vector<int>(numAxes, 0);
	}

	SDL_free(joystickIds);

	mJoysticksLock.unlock();

	computeLastKnownPlayersDeviceIndexes();

	joystickChanged.invoke([](IJoystickChangedEvent* c)
	    { c->onJoystickChanged(); });

	SDL_SetJoystickEventsEnabled(true);
}
