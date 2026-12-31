#include "InputManager.h"

#include "InputConfig.h"
#include "InputConfigLoad.h"
#include "InputConfigSave.h"
#include "Paths.h"
#include "Scripting.h"
#include "es_rust_core_input.h"
#include "utils/RustText.h"

#include <cassert>

std::string findSharedFile(const std::string& name);

bool InputManager::loadInputConfig(InputConfig* config)
{
	const std::string path = getConfigPath();
	const std::string sharedPath = findSharedFile("es_input.cfg");
	const std::string defaults = findSharedFile("es_input_batocera.cfg");
	uint8_t steps[8];
	const size_t count = es_core_config_load_steps(config->getDeviceId(), steps, sizeof(steps));
	for (size_t i = 0; i < count; i++)
	{
		switch (static_cast<EsCoreConfigStep>(steps[i]))
		{
		case ES_CORE_CONFIG_USER_EXACT:
			if (InputConfigLoad::read(path, *config, false))
				return true;
			break;
		case ES_CORE_CONFIG_SHARED_EXACT:
			// The configuration of ES for the same device
			if (!sharedPath.empty() && InputConfigLoad::read(sharedPath, *config, false))
				return true;
			break;
		case ES_CORE_CONFIG_KEYBOARD_DEFAULTS:
			// Batocera's keys for the keyboard: arrows, Enter, Escape...
			if (InputConfigLoad::read(defaults, *config, false))
				return true;
			break;
		case ES_CORE_CONFIG_BATOCERA:
			// Batocera's mappings of the pad, converted from RetroArch's udev numbers
			if (tryLoadBatoceraInputConfig(defaults, config))
				return true;
			break;
		case ES_CORE_CONFIG_USER_APPROXIMATE:
			// A pad of the same GUID or name
			if (InputConfigLoad::read(path, *config, true))
				return true;
			break;
		case ES_CORE_CONFIG_SHARED_APPROXIMATE:
			if (!sharedPath.empty() && InputConfigLoad::read(sharedPath, *config, true))
				return true;
			break;
		}
	}
	return false;
}

std::string findSharedFile(const std::string& name);

void InputManager::loadDefaultGunConfig()
{
#ifdef HAVE_UDEV
	InputConfig* cfg = getInputConfigByDevice(DEVICE_GUN);

	cfg->clear();
	const size_t count = es_core_default_gun_mapping_count();
	for (size_t i = 0; i < count; i++)
	{
		EsText name{};
		int32_t code = 0;
		if (es_core_default_gun_mapping(i, &name, &code))
			cfg->mapInput(Utils::RustText::text(name), Input(DEVICE_GUN, TYPE_BUTTON, code, 1, true));
	}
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
