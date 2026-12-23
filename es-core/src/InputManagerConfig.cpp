#include "InputManager.h"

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
#include "utils/XmlDocument.h"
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

std::string findSharedFile(const std::string& name);

bool InputManager::loadInputConfig(InputConfig* config)
{
	std::string path = getConfigPath();

	// Find exact device
	if (tryLoadInputConfig(path, config, false))
		return true;

	// Find system exact device
	std::string sharedPath = findSharedFile("es_input.cfg");
	if (!sharedPath.empty() && tryLoadInputConfig(sharedPath, config, false))
		return true;

	// The mappings of Batocera, for the same pad
	if (tryLoadBatoceraInputConfig(findSharedFile("es_input_batocera.cfg"), config))
		return true;

	// Find user Approximative device
	if (tryLoadInputConfig(path, config, true))
		return true;

	// Find system Approximative device
	if (!sharedPath.empty() && tryLoadInputConfig(sharedPath, config, true))
		return true;

	return false;
}

// used in an "emergency" where no keyboard config could be loaded from the inputmanager config file
// allows the user to select to reconfigure in menus if this happens without having to delete es_input.cfg manually
void InputManager::loadDefaultKBConfig()
{
	InputConfig* cfg = getInputConfigByDevice(DEVICE_KEYBOARD);

	cfg->clear();
	cfg->mapInput("up", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_UP, 1, true));
	cfg->mapInput("down", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_DOWN, 1, true));
	cfg->mapInput("left", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_LEFT, 1, true));
	cfg->mapInput("right", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_RIGHT, 1, true));

	cfg->mapInput(BUTTON_OK, Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_RETURN, 1, true));
	cfg->mapInput(BUTTON_BACK, Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_ESCAPE, 1, true));
	cfg->mapInput("start", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_F1, 1, true));
	cfg->mapInput("select", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_F2, 1, true));

	cfg->mapInput("pageup", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_RIGHTBRACKET, 1, true));
	cfg->mapInput("pagedown", Input(DEVICE_KEYBOARD, TYPE_KEY, SDLK_LEFTBRACKET, 1, true));
}

std::string findSharedFile(const std::string& name);

void InputManager::loadDefaultGunConfig()
{
#ifdef HAVE_UDEV
	InputConfig* cfg = getInputConfigByDevice(DEVICE_GUN);

	cfg->clear();
	cfg->mapInput("up", Input(DEVICE_GUN, TYPE_BUTTON, BTN_5, 1, true));
	cfg->mapInput("down", Input(DEVICE_GUN, TYPE_BUTTON, BTN_6, 1, true));
	cfg->mapInput("left", Input(DEVICE_GUN, TYPE_BUTTON, BTN_7, 1, true));
	cfg->mapInput("right", Input(DEVICE_GUN, TYPE_BUTTON, BTN_8, 1, true));
	cfg->mapInput("start", Input(DEVICE_GUN, TYPE_BUTTON, BTN_MIDDLE, 1, true));
	cfg->mapInput("select", Input(DEVICE_GUN, TYPE_BUTTON, BTN_1, 1, true));
#endif
}

void InputManager::writeDeviceConfig(InputConfig* config)
{
	assert(initialized());

	std::string path = getConfigPath();

	Utils::Xml::Document doc;
	if (Utils::FileSystem::exists(path))
	{
		// merge files
		std::string error;
		if (!doc.read(path, error))
		{
			LOG(LogError) << "Error parsing input config: " << error;

			// the devices after the error are about to be lost
			Utils::FileSystem::copyFile(path, path + ".damaged");
		}
	}

	Utils::Xml::Node root = doc.root().child("inputList");
	if (!root)
		root = doc.root().appendChild("inputList");

	// delete the old entry if it exists
	for (auto& item : root.children("inputConfig"))
	{
		if (item.attribute("deviceGUID") == config->getDeviceGUIDString() && item.attribute("deviceName") == config->getDeviceName())
		{
			item.remove();
			break;
		}
	}

	config->writeToXML(root);
	if (!doc.save(path))
		LOG(LogError) << "Unable to save " << path;

	/* create a es_last_input.cfg so that people can easily share their config */
	Utils::Xml::Document lastdoc;
	Utils::Xml::Node lastroot = lastdoc.root().appendChild("inputList");
	config->writeToXML(lastroot);
	lastdoc.save(getTemporaryConfigPath(), true);

	Scripting::fireEvent("config-changed");
	Scripting::fireEvent("controls-changed");

	// execute any onFinish commands and re-load the config for changes
	doOnFinish();
	loadInputConfig(config);
}

std::string InputManager::getConfigPath()
{
	return Paths::getConfigPath() + "/es_input.cfg";
}

std::string InputManager::getTemporaryConfigPath()
{
	return Paths::getStatePath() + "/es_last_input.cfg";
}
