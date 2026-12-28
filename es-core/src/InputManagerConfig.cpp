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
#include "InputConfigLoad.h"
#include "InputConfigSave.h"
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
	if (InputConfigLoad::read(path, *config, false))
		return true;

	// Find system exact device
	std::string sharedPath = findSharedFile("es_input.cfg");
	if (!sharedPath.empty() && InputConfigLoad::read(sharedPath, *config, false))
		return true;

	// The mappings of Batocera, for the same pad
	// the keys of the arrows, Enter, Escape... until the player chooses others
	const std::string defaults = findSharedFile("es_input_batocera.cfg");
	if (config->getDeviceId() == DEVICE_KEYBOARD && InputConfigLoad::read(defaults, *config, false))
		return true;

	if (tryLoadBatoceraInputConfig(defaults, config))
		return true;

	// Find user Approximative device
	if (InputConfigLoad::read(path, *config, true))
		return true;

	// Find system Approximative device
	if (!sharedPath.empty() && InputConfigLoad::read(sharedPath, *config, true))
		return true;

	return false;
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

	InputConfigSave::save(getConfigPath(), *config);
	/* create a es_last_input.cfg so that people can easily share their config */
	InputConfigSave::write(getTemporaryConfigPath(), { config });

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
