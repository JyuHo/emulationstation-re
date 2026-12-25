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
#include "SdlAxis.h"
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

// Tries the device configurations in priority order: exact GUID+name, GUID,
// then name, with an optional approximate pass. The first match wins.
bool InputManager::tryLoadInputConfig(const std::string& path, InputConfig* config, bool allowApproximate)
{
	pugi::xml_node configNode(nullptr);

	if (!Utils::FileSystem::exists(path))
		return false;

	pugi::xml_document doc;
	pugi::xml_parse_result res = doc.load_file(WINSTRINGW(path).c_str());

	if (!res)
	{
		LOG(LogError) << "Error parsing input config: " << res.description();
		return false;
	}

	pugi::xml_node root = doc.child("inputList");
	if (!root)
		return false;

	// Search for exact match guid + name
	for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
	{
		if (strcmp(config->getDeviceGUIDString().c_str(), item.attribute("deviceGUID").value()) == 0 && strcmp(config->getDeviceName().c_str(), item.attribute("deviceName").value()) == 0)
		{
			configNode = item;
			break;
		}
	}

	// Search for guid + name match but test guid without the new crc16 bytes (SDL2 2.26)
	if (!configNode)
	{
		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
		{
			// Remove CRC-16 encoding from SDL2 2.26+ guids
			std::string guid = config->getDeviceGUIDString();
			for (int i = 4; i < 8 && i < (int)guid.length(); i++)
				guid[i] = '0';

			if (guid != config->getDeviceGUIDString())
				if (strcmp(guid.c_str(), item.attribute("deviceGUID").value()) == 0 && strcmp(config->getDeviceName().c_str(), item.attribute("deviceName").value()) == 0)
				{
					configNode = item;
					break;
				}
		}
	}

	// Search for exact match guid
	if (!configNode && allowApproximate)
	{
		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
		{
			if (strcmp(config->getDeviceGUIDString().c_str(), item.attribute("deviceGUID").value()) == 0)
			{
				LOG(LogInfo) << "Approximative device found using guid=" << configNode.attribute("deviceGUID").value() << " name=" << configNode.attribute("deviceName").value() << ")";
				configNode = item;
				break;
			}
		}
	}

	// Search for name match
	if (!configNode && allowApproximate)
	{
		for (pugi::xml_node item = root.child("inputConfig"); item; item = item.next_sibling("inputConfig"))
		{
			if (strcmp(config->getDeviceName().c_str(), item.attribute("deviceName").value()) == 0)
			{
				LOG(LogInfo) << "Approximative device found using guid=" << configNode.attribute("deviceGUID").value() << " name=" << configNode.attribute("deviceName").value() << ")";
				configNode = item;
				break;
			}
		}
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
			const SdlAxis axis = readSdlAxis(value.substr(idx + 1));
			input.type = InputType::TYPE_AXIS;
			input.id = axis.id;
			input.value = axis.direction * valueSign;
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

static std::string guidWithoutCrc(std::string guid)
{
	guid = Utils::String::toLower(guid);
	if (guid.size() == 32)
		guid.replace(4, 4, "0000");
	return guid;
}

bool InputManager::tryLoadBatoceraInputConfig(const std::string& path, InputConfig* config)
{
	if (path.empty() || config->getDeviceId() < 0)
		return false;

	auto layout = es::launcher::EvdevLayout::read(config->getDevicePath());
	if (!layout)
		return false;

	pugi::xml_document doc;
	if (!doc.load_file(path.c_str()))
		return false;

	pugi::xml_node root = doc.child("inputList");
	std::string guid = guidWithoutCrc(config->getDeviceGUIDString());

	// same GUID and evdev name, else same GUID (bus, vendor, product, version)
	pugi::xml_node configNode;
	for (bool withName : { true, false })
	{
		for (pugi::xml_node item = root.child("inputConfig"); item && !configNode; item = item.next_sibling("inputConfig"))
		{
			if (std::string(item.attribute("type").value()) != "joystick" || guidWithoutCrc(item.attribute("deviceGUID").value()) != guid)
				continue;
			if (!withName || layout->name() == item.attribute("deviceName").value())
				configNode = item;
		}
		if (configNode)
			break;
	}

	if (!configNode)
		return false;

	// Batocera's ids are RetroArch udev numbers: back to SDL's
	pugi::xml_document converted;
	pugi::xml_node node = converted.append_child("inputConfig");
	for (pugi::xml_node input = configNode.child("input"); input; input = input.next_sibling("input"))
	{
		std::string type = input.attribute("type").value();
		es::launcher::InputBinding binding;
		if (type == "button")
			binding.type = es::launcher::InputBinding::Type::Button;
		else if (type == "axis")
			binding.type = es::launcher::InputBinding::Type::Axis;
		else if (type == "hat")
			binding.type = es::launcher::InputBinding::Type::Hat;
		else
			continue;
		binding.id = input.attribute("id").as_int();
		binding.value = input.attribute("value").as_int();

		auto sdl = layout->udevToSdl(binding);
		if (!sdl)
			continue;

		pugi::xml_node copy = node.append_child("input");
		copy.append_attribute("name") = input.attribute("name").value();
		copy.append_attribute("type") = type.c_str();
		copy.append_attribute("id") = sdl->id;
		copy.append_attribute("value") = sdl->value;
	}

	if (!node.child("input"))
		return false;

	LOG(LogInfo) << "Using Batocera's mapping of " << configNode.attribute("deviceName").value() << " (" << configNode.attribute("deviceGUID").value() << ") for " << config->getDeviceName();
	config->loadFromXML(node);
	return true;
}
