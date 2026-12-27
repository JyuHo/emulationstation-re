#include "InputManager.h"

#include "es_rust.h"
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
#include "utils/RustText.h"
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

bool InputManager::loadFromSdlMapping(InputConfig* config, const std::string& mapping)
{
#ifdef INVERTEDINPUTCONFIG
	const bool isASouth = true;
#else
	const bool isASouth = false;
#endif

	struct Reading
	{
		InputConfig* config;
		bool isConfigured;
	};

	Reading reading = { config, false };
	const auto add = [](void* out, EsText name, EsInput input)
	{
		auto* current = static_cast<Reading*>(out);
		current->config->mapInput(Utils::RustText::text(name), Input(current->config->getDeviceId(), static_cast<InputType>(input.kind), input.id, input.value, true));
		current->isConfigured = true;
	};
	const auto addUnknown = [](void*, const uint8_t* name, size_t length)
	{
		LOG(LogError) << "[InputDevice] Unknown mapping: " << Utils::RustText::text({ name, length });
	};
	es_inputs_read_sdl(Utils::RustText::view(mapping), isASouth, &reading, add, addUnknown);

	if (reading.isConfigured)
	{
		// Use select button if hotkey is undefined
		Input tmp;
		if (!config->getInputByName("hotkey", &tmp))
			if (config->getInputByName("select", &tmp))
				config->mapInput("hotkey", tmp);
	}

	return reading.isConfigured;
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
