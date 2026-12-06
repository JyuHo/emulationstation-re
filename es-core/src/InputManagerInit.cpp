#include "InputManager.h"
#include "InputManagerInternal.h"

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

void InputManager::init()
{
	if (initialized())
		deinit();

	mKeyboardInputConfig = new InputConfig(DEVICE_KEYBOARD, -1, "Keyboard", KEYBOARD_GUID_STRING, 0, 0, 0);
	loadInputConfig(mKeyboardInputConfig);

	rebuildAllJoysticks(false);

#ifdef HAVE_LIBCEC
	SDL_USER_CECBUTTONDOWN = SDL_RegisterEvents(2);
	SDL_USER_CECBUTTONUP = SDL_USER_CECBUTTONDOWN + 1;
	CECInput::init();
	mCECInputConfig = new InputConfig(DEVICE_CEC, -1, "CEC", CEC_GUID_STRING, 0, 0, 0);
	loadInputConfig(mCECInputConfig);
#else
	mCECInputConfig = nullptr;
#endif

	mGunInputConfig = new InputConfig(DEVICE_GUN, -1, "Gun", GUN_GUID_STRING, 0, 0, 0);
	loadDefaultGunConfig();

	// Mouse input, hardcoded not configurable with es_input.cfg
	mMouseButtonsInputConfig = new InputConfig(DEVICE_MOUSE, -1, "Mouse", CEC_GUID_STRING, 0, 0, 0);
	mMouseButtonsInputConfig->mapInput(BUTTON_OK, Input(DEVICE_MOUSE, TYPE_BUTTON, 1, 1, true));
	mMouseButtonsInputConfig->mapInput(BUTTON_BACK, Input(DEVICE_MOUSE, TYPE_BUTTON, 3, 1, true));

	mGunManager = new GunManager();
}

std::vector<std::string> InputManager::getMice()
{
	std::vector<std::string> mice;

#ifdef HAVE_UDEV
	struct udev* udev;
	struct udev_list_entry* devs = nullptr;
	struct udev_list_entry* item = nullptr;
	char ident[256];

	udev = udev_new();
	if (udev != nullptr)
	{
		struct udev_enumerate* enumerate = udev_enumerate_new(udev);
		udev_enumerate_add_match_property(enumerate, "ID_INPUT_MOUSE", "1");
		udev_enumerate_add_match_subsystem(enumerate, "input");
		udev_enumerate_scan_devices(enumerate);
		devs = udev_enumerate_get_list_entry(enumerate);

		for (item = devs; item; item = udev_list_entry_get_next(item))
		{
			const char* name = udev_list_entry_get_name(item);
			struct udev_device* dev = udev_device_new_from_syspath(udev, name);

			const char* devnode;
			devnode = udev_device_get_devnode(dev);
			if (devnode != nullptr)
			{
				int fd = open(devnode, O_RDONLY | O_NONBLOCK);
				if (fd >= 0)
				{
					if (ioctl(fd, EVIOCGNAME(sizeof(ident)), ident) > 0)
					{
						mice.push_back(std::string(ident));
					}
					close(fd);
				}
			}
			udev_device_unref(dev);
		}

		udev_unref(udev);
	}
#endif
	return mice;
}

void InputManager::deinit()
{
	if (!initialized())
		return;

	clearJoysticks();

	if (mKeyboardInputConfig != nullptr)
	{
		delete mKeyboardInputConfig;
		mKeyboardInputConfig = nullptr;
	}

	if (mCECInputConfig != nullptr)
	{
		delete mCECInputConfig;
		mCECInputConfig = nullptr;
	}

	if (mMouseButtonsInputConfig != nullptr)
	{
		delete mMouseButtonsInputConfig;
		mMouseButtonsInputConfig = nullptr;
	}

	if (mGunInputConfig != nullptr)
	{
		delete mGunInputConfig;
		mGunInputConfig = nullptr;
	}

#ifdef HAVE_LIBCEC
	CECInput::deinit();
#endif

	SDL_SetJoystickEventsEnabled(false);
	SDL_QuitSubSystem(SDL_INIT_JOYSTICK);

	if (mGunManager != nullptr)
	{
		delete mGunManager;
		mGunManager = nullptr;
	}
}
