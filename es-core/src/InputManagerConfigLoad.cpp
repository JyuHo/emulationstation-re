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
#include "InputConfigFile.h"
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

// Tries the device configurations in priority order: exact GUID+name, GUID,
// then name, with an optional approximate pass. The first match wins.
bool InputManager::tryLoadInputConfig(const std::string& path, InputConfig* config, bool allowApproximate)
{
	if (!Utils::FileSystem::exists(path))
		return false;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
	{
		LOG(LogError) << "Error parsing input config: " << error;
		return false;
	}

	const std::string guid = config->getDeviceGUIDString();
	const std::string name = config->getDeviceName();
	const Utils::Xml::Node root = doc.root().child("inputList");

	Utils::Xml::Node configNode = InputConfigFile::find(root, guid, name);
	if (!configNode && allowApproximate)
	{
		configNode = InputConfigFile::findApproximate(root, guid, name);
		if (configNode)
			LOG(LogInfo) << "Approximative device found using guid=" << configNode.attribute("deviceGUID") << " name=" << configNode.attribute("deviceName");
	}

	if (!configNode)
		return false;

	config->loadFromXML(configNode);
	return true;
}

// NOLINTNEXTLINE(bugprone-throwing-static-initialization): fixed SDL mapping table
static std::map<std::string, std::string> _sdlToEsMapping = {
#ifdef INVERTEDINPUTCONFIG
	{ "a", "a" },
	{ "b", "b" },
#else
	{ "a", "b" },
	{ "b", "a" },
#endif
	{ "x", "y" },
	{ "y", "x" },
	{ "back", "select" },
	{ "start", "start" },
	{ "leftshoulder", "pageup" },
	{ "rightshoulder", "pagedown" },
	{ "dpup", "up" },
	{ "dpright", "right" },
	{ "dpdown", "down" },
	{ "dpleft", "left" },
	{ "leftx", "joystick1left" },
	{ "lefty", "joystick1up" },
	{ "rightx", "joystick2left" },
	{ "righty", "joystick2up" },
	{ "lefttrigger", "l2" },
	{ "righttrigger", "r2" },
	{ "leftstick", "l3" },
	{ "rightstick", "r3" }
	// { "guide",         "hotkey" } // Better take select for hotkey ?
};

bool InputManager::loadFromSdlMapping(InputConfig* config, const std::string& mapping)
{
	bool isConfigured = false;

	auto mapArray = Utils::String::split(mapping, ',', true);
	for (const auto& tt : mapArray)
	{
		size_t pos = tt.find(':');
		if (pos == std::string::npos)
			continue;

		std::string key = tt.substr(0, pos);
		std::string value = tt.substr(pos + 1);

		auto inputName = _sdlToEsMapping.find(key);
		if (inputName == _sdlToEsMapping.cend())
		{
			static const std::set<std::string> ignoredKeys = {
				"platform", "crc", "hint", "sdk", "guide", "touchpad",
				"paddle1", "paddle2", "paddle3", "paddle4",
				"misc1", "misc2", "misc3", "misc4", "misc5", "misc6"
			};

			if (ignoredKeys.count(key) == 0)
				LOG(LogError) << "[InputDevice] Unknown mapping: " << key;

			continue;
		}

		int valueSign = 1;
		int idx = 0;

		switch (value[idx])
		{
		case '-':
			valueSign = -1;
			idx++;
			break;
		case '+':
			idx++;
			break;
		}

		Input input;
		input.device = config->getDeviceId();
		input.type = InputType::TYPE_COUNT;
		input.configured = false;

		switch (value[idx])
		{
		case 'a':
		{
			input.type = InputType::TYPE_AXIS;
			input.id = Utils::String::toInteger(value.substr(idx + 1));
			input.value = 1 * valueSign;
			input.configured = true;

			// Invert directions for these mappings
			if (inputName->second == "joystick1up" || inputName->second == "joystick1left" || inputName->second == "joystick2up" || inputName->second == "joystick2left")
				input.value *= -1;
		}
		break;
		case 'b':
		{
			input.type = InputType::TYPE_BUTTON;
			input.id = Utils::String::toInteger(value.substr(idx + 1));
			input.value = 1;
			input.configured = true;
		}
		break;
		case 'h':
		{
			auto hatIds = Utils::String::split(value.substr(idx + 1), '.', true);
			if (hatIds.size() > 1)
			{
				input.type = InputType::TYPE_HAT;
				input.id = Utils::String::toInteger(hatIds[0]);
				input.value = Utils::String::toInteger(hatIds[1]);
				input.configured = true;
			}
		}
		break;
		}

		if (input.configured)
		{

			config->mapInput(inputName->second, input);
			isConfigured = true;
		}
	}

	if (isConfigured)
	{
		// Use select button if hotkey is undefined
		Input tmp;
		if (!config->getInputByName("hotkey", &tmp))
			if (config->getInputByName("select", &tmp))
				config->mapInput("hotkey", tmp);
	}

	return isConfigured;
}

// A file shipped with ES: next to the executable, then in the system configuration and data folders
std::string findSharedFile(const std::string& fileName)
{
	std::vector<std::string> roots = { Paths::getEmulationStationPath() };
	roots.insert(roots.end(), Paths::getSystemConfigPaths().cbegin(), Paths::getSystemConfigPaths().cend());
	roots.insert(roots.end(), Paths::getSystemDataPaths().cbegin(), Paths::getSystemDataPaths().cend());

	for (const auto& root : roots)
	{
		if (root.empty())
			continue;

		std::string candidate = root;
		candidate += '/';
		candidate += fileName;

		if (Utils::FileSystem::exists(candidate))
			return candidate;
	}

	return std::string();
}

bool InputManager::tryLoadBatoceraInputConfig(const std::string& path, InputConfig* config)
{
	if (path.empty() || config->getDeviceId() < 0)
		return false;

	auto layout = es::launcher::EvdevLayout::read(config->getDevicePath());
	if (!layout)
		return false;

	Utils::Xml::Document doc;
	std::string error;
	if (!doc.read(path, error))
		return false;

	const Utils::Xml::Node configNode = InputConfigFile::findBatocera(doc.root().child("inputList"), config->getDeviceGUIDString(), layout->name());
	if (!configNode)
		return false;

	// Batocera's ids are RetroArch udev numbers: back to SDL's
	Utils::Xml::Document converted;
	Utils::Xml::Node node = converted.root().appendChild("inputConfig");
	for (const auto& input : configNode.children("input"))
	{
		std::string type = input.attribute("type");
		es::launcher::InputBinding binding;
		if (type == "button")
			binding.type = es::launcher::InputBinding::Type::Button;
		else if (type == "axis")
			binding.type = es::launcher::InputBinding::Type::Axis;
		else if (type == "hat")
			binding.type = es::launcher::InputBinding::Type::Hat;
		else
			continue;
		binding.id = input.integerAttribute("id");
		binding.value = input.integerAttribute("value");

		auto sdl = layout->udevToSdl(binding);
		if (!sdl)
			continue;

		Utils::Xml::Node copy = node.appendChild("input");
		copy.addAttribute("name", input.attribute("name"));
		copy.addAttribute("type", type);
		copy.addAttribute("id", std::to_string(sdl->id));
		copy.addAttribute("value", std::to_string(sdl->value));
	}

	if (!node.child("input"))
		return false;

	LOG(LogInfo) << "Using Batocera's mapping of " << configNode.attribute("deviceName") << " (" << configNode.attribute("deviceGUID") << ") for " << config->getDeviceName();
	config->loadFromXML(node);
	return true;
}
