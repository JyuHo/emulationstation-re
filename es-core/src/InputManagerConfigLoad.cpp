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
#include "InputConfigLoad.h"
#include "utils/RustText.h"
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

	return InputConfigLoad::readBatocera(path, *config, *layout);
}
